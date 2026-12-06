<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-06 21:42:39 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261204-managed-system-overview.md` (全体管理文書)、`261204-managed-system-discussion.md` (検討用 Markdown)、`261204-managed-system-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261204 管理された system 関数 最終仕様

この文書は、`app/cplat` の子プロセス API に加える「管理された外部コマンドの実行」の最終仕様です。  
行番号と件数は、cplat `309b218b` と testfw `ccd54c1` で確かめた値です。

## 目的

`app/cplat` の子プロセス API で、次の 2 つを Linux と Windows の双方で実現します。

- 期限つきで外部コマンドを実行し、期限切れのときに、起動したプロセスを子孫ごと、後始末の機会を与えてから確実に終了させること。
- 実行体は直接実行し、OS が直接実行できないファイルと 1 本のコマンド文字列はシェル経由で実行すること。

想定する呼び出し元は、レガシ コードにある `system()` 呼び出しの置き換えと、サービスやデーモンなど端末を持たないプログラムからの外部コマンドの実行です。  
端末で対話的に使うコマンドからの実行は、主な想定に含めません。

## 対象と範囲

### 対象

- 既存の `cplat_process_options` への項目の追加 (終了させる範囲、終了の依頼の猶予時間、シェルへの回送、出力の取り込み)。
- 文字列を受け取る新しい公開関数 1 つの追加。
- 既存の `cplat_process_start()`、`cplat_process_run_sync()`、`cplat_process_terminate()` の動作の拡張。
- Windows のバッチ ファイルの扱いの見直し (既存の関数を含む)。
- 同期の実行の待機中に親が受けた終了要求の、子への中継。
- `prod/libsrc/cplat/service/service_linux.c` の外部コマンドの実行 (`run_command()` と `popen()`) の置き換え。
- cplat の前提 (前提とする環境と、シグナル ハンドラーなどアプリケーションへの制約) をまとめる文書 `docs/prerequisites.md` の新設と、既存の記載の参照への置き換え。
- testfw への、新しく呼ぶ OS の関数の mock の追加。

### 対象外

- 終了の理由 (シグナルの番号など) を返す出力の追加。終了の伝え方は、既存の `cplat_process_run_sync()` と同じです。
- 強制終了の後に、グループやジョブの中の全プロセスの終了を待つこと。待つのは直接の子の回収だけです。
- Linux で、自分でプロセス グループを抜けた子孫 (`setsid()` や `setpgid()` を呼ぶコマンド) の終了。
- 非同期の起動 (`cplat_process_start()`) での、終了要求の中継と出力の取り込み。
- cplat がメモリにためた出力を、終了の後にまとめて返す機能。
- Windows で、拡張子のないコマンド名からバッチ ファイルを探すこと (`PATHEXT` に従う探索)。
- `cmd.exe` 用のエスケープの実装。安全に渡せない引数は、エラーにします。
- Windows の名前とパスワードによる起動 (`CreateProcessWithLogonW` の経路) と、子孫の管理の組み合わせ。

## 仕様

### 公開 API の変更

変更するヘッダーは `prod/include/cplat/runtime/process.h` です。  
識別子は、`docs/coding-guideline.md` の「API 命名規約」(公開関数は `cplat_<カテゴリ名詞>_<動詞または属性>`、列挙型と関数ポインター型に `_t` を付けず、関数ポインター型は `_fn` で終える) に従って定めたものです。実装の際に規範との不一致が見つかった場合は、対象成果物への書き込みを止めて確認します。

#### 追加する型

```c
/** 強制終了と終了の依頼が及ぶ範囲。 */
typedef enum cplat_process_termination_scope
{
    CPLAT_PROCESS_TERMINATION_SCOPE_CHILD = 0,      /* 直接の子だけ (既定。現在の動作) */
    CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS = 1 /* 子孫まで */
} cplat_process_termination_scope;

/** OS が直接実行できないファイルの扱い。 */
typedef enum cplat_process_shell_route
{
    CPLAT_PROCESS_SHELL_ROUTE_NEVER = 0,              /* シェルへ回さない (既定。現在の動作) */
    CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE = 1 /* 直接実行できないファイルだけをシェルへ回す */
} cplat_process_shell_route;

/** 取り込んだ出力の出力元。 */
typedef enum cplat_process_output_stream
{
    CPLAT_PROCESS_OUTPUT_STREAM_STDOUT = 1,
    CPLAT_PROCESS_OUTPUT_STREAM_STDERR = 2
} cplat_process_output_stream;

/** 取り込んだ出力を受け取るコールバック。data は NUL 終端しない。size は 1 以上。 */
typedef void (*cplat_process_output_fn)(cplat_process_output_stream stream, const char *data, size_t size,
                                        void *context);
```

`cplat_process_stdio_mode` に、`CPLAT_PROCESS_STDIO_CALLBACK = 3` を加えます。

#### cplat_process_options へ追加する項目

Table: cplat_process_options へ追加する項目

| 項目 | 型 | ゼロ初期化の意味 | 内容 |
| --- | --- | --- | --- |
| `termination_scope` | `cplat_process_termination_scope` | 直接の子だけ | `DESCENDANTS` を指定すると、子を独立したプロセス グループ (Linux) またはジョブ (Windows) に入れて起動します。 |
| `termination_grace_period` | `cplat_timespan` | 0 (依頼せずに強制終了) | 終了の依頼から強制終了までの猶予時間です。0 より大きい値は、`termination_scope` が `DESCENDANTS` の場合だけ指定できます。 負の値と無期限は `CPLAT_ERR_INVALID_ARGUMENT` を返し、子を起動しません (Q-041 A)。 |
| `shell_route` | `cplat_process_shell_route` | シェルへ回さない | `NON_EXECUTABLE_FILE` を指定すると、OS が直接実行できないファイルをシェル経由で実行します。 |
| `output_fn` | `cplat_process_output_fn` | NULL (取り込まない) | `stdout_spec` または `stderr_spec` の `mode` が `CALLBACK` の場合に、出力を受け取るコールバックです。 |
| `output_context` | `void *` | NULL | `output_fn` へ渡す任意のポインターです。 |

- ゼロ初期化した `cplat_process_options` の動作は、「Windows のバッチ ファイル」の節に記載する 1 点を除き、現在と同じです。
- `cplat_process_options` に予約フィールドとサイズの項目は加えません。構造体の大きさが変わるため、利用側は再コンパイルが必要です。
- `cplat_timespan` のゼロ初期化は、長さ 0 を表します (`prod/include/cplat/clock/timespan.h`。無期限は `tv_nsec` が -1)。

#### 追加する公開関数

```c
CPLAT_EXPORT int CPLAT_API cplat_process_run_shell_sync(const char *command, const cplat_process_options *options,
                                                        cplat_timespan timeout, int *exit_code_out);
```

- `command` は、シェルへ渡す 1 本のコマンド文字列 (UTF-8) です。NULL と空文字列は `CPLAT_ERR_INVALID_ARGUMENT` です。
- `options` は NULL を渡せます。NULL は、ゼロ初期化と同じです。`options->argv` は NULL でなければなりません。`shell_route` は参照しません。
- `termination_scope` の指定に関係なく、子孫まで終了させます。
- `timeout`、`exit_code_out`、戻り値は、`cplat_process_run_sync()` と同じです。

### コマンドの実行経路

#### argv の入口

argv の入口は、既存の `cplat_process_start()` と `cplat_process_run_sync()` です。

Table: argv で受け取ったコマンドの実行経路

| 対象 | `shell_route` が `NEVER` | `shell_route` が `NON_EXECUTABLE_FILE` |
| --- | --- | --- |
| 実行体 | 直接実行します。 | 直接実行します。 |
| 見つからないコマンド | 現在と同じ失敗です。 | 現在と同じ失敗です。シェルへは回しません。 |
| Linux で `execve()` が `ENOEXEC` で失敗するファイル | 現在と同じく、子プロセスが診断を書いて終了コード 127 で終了します。 | `/bin/sh` にファイルのパスと残りの引数を渡して実行します (`/bin/sh <パス> <引数>...`)。 |
| Windows のバッチ ファイル (`argv[0]` の拡張子が `.bat` または `.cmd`。大文字と小文字を区別しない) | 起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。 | 固定の `cmd.exe` 経由で実行します。 |

- Linux の `#!` 行のあるスクリプトは、カーネルが直接実行するため、実行体として扱います。
- Linux のシェルへの回送に使う引数の配列は、`fork()` の前に親で確保します。`fork()` の後の子では、メモリを確保しません。
- Windows で拡張子のない名前には、`CreateProcessW` が `.exe` だけを補います。バッチ ファイルは、拡張子を明示した場合だけ対象になります。
- `process.h` の 228 行目にある「`ENOEXEC` の場合に `/bin/sh` で実行し直さず、失敗として報告します」は、`shell_route` が `NEVER` の場合の動作として残します。

#### 文字列の入口

`cplat_process_run_shell_sync()` は、文字列を解析せず、常にシェルへ渡します。

- Linux: `/bin/sh -c <command>` を起動します。
- Windows: `<システム ディレクトリ>\cmd.exe /d /s /c "<command>"` を起動します。`command` は引用も変換もせず、全体を二重引用符で 1 回だけ囲みます。

#### Windows のシェル

- シェルは、`GetSystemDirectoryW` で得たシステム ディレクトリの `cmd.exe` に固定します。環境変数 `COMSPEC` と `PATH` には従いません。
- `CreateProcessW` などの `lpApplicationName` に `cmd.exe` の完全なパスを渡します。
- `/d` で AutoRun を無効にし、`/s` で最初と最後の二重引用符だけを取り除かせます。

#### Windows のバッチ ファイル

バッチ ファイルを argv で実行する場合 (`shell_route` が `NON_EXECUTABLE_FILE`) は、次の規則で実行します。

- コマンド ラインは、`cmd.exe /d /s /c ""<バッチのパス>" "<引数 1>" "<引数 2>" ..."` の形に組み立てます。パスと各引数は、必ず二重引用符で囲みます。
- パスと引数のいずれかが次の文字を含む場合は、起動せずに `CPLAT_ERR_INVALID_ARGUMENT` を返します。
    - 二重引用符 (`"`)、パーセント (`%`)、感嘆符 (`!`)、キャレット (`^`)
    - アンパサンド (`&`)、縦線 (`|`)、不等号 (`<`、`>`)、丸括弧 (`(`、`)`)
    - 復帰と改行 (CR、LF)
- 上記以外の文字 (空白、`[ ] { } = ; ' + , ~`、バッククォートなど) は、二重引用符の中で区切りとして働かないため、そのまま渡します。

> [!IMPORTANT]
> ゼロ初期化した `cplat_process_options` で Windows のバッチ ファイルを指定した場合の動作が、現在と変わります。  
> 現在は、`CreateProcessW` がバッチ ファイルを暗黙に `cmd.exe` で実行し、実行体向けの規則で引用した引数が別のコマンドとして実行される場合があります (Windows 11 の実機で確認済み)。  
> 変更後は、起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。バッチ ファイルを実行する呼び出し側は、`shell_route` に `NON_EXECUTABLE_FILE` を指定します。  
> この扱いは、「既存の関数でもバッチ ファイルを同じ規則で扱う」ことと、「シェルへの回送は項目で有効にした場合だけ行う」ことの両方を満たし、引数が別のコマンドとして実行される暗黙の実行をなくします。リポジトリの中に、ゼロ初期化のままバッチ ファイルを起動している呼び出し元は見つかっていません。

### 子孫の管理と終了

#### 起動

`termination_scope` が `DESCENDANTS` の場合と、`cplat_process_run_shell_sync()` の場合は、次のとおり起動します。

- Linux: 子を新しいプロセス グループの先頭にします。`fork()` の後、子と親の双方で `setpgid()` を呼びます。
- Windows: ジョブ オブジェクトを作り、`CREATE_NEW_PROCESS_GROUP` を指定して起動します。ジョブには、ジョブから抜ける設定 (`JOB_OBJECT_LIMIT_BREAKAWAY_OK` など) と、ハンドルを閉じたときに終了させる設定を付けません。

Table: Windows の起動経路ごとのジョブへの入れ方

| 起動経路 | ジョブへの入れ方 |
| --- | --- |
| `CreateProcessW` (現在のユーザー) | 属性リストの個数を 1 から 2 に増やし、`PROC_THREAD_ATTRIBUTE_JOB_LIST` を加えます。 |
| `CreateProcessAsUserW` (トークンの指定) | 同上です。 |
| `CreateProcessWithTokenW` (トークンの指定で特権が不足した場合) | `CREATE_SUSPENDED` で起動し、`AssignProcessToJobObject` で割り当ててから `ResumeThread` で再開します。割り当てまたは再開に失敗した場合は、起動したプロセスを終了させてエラーを返します。 |
| `CreateProcessWithLogonW` (名前とパスワードの指定) | 起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。 |

- ジョブの作成に失敗した場合は、起動せずに OS のエラーに対応する結果コードを返します。
- ジョブのハンドルは `cplat_process` が保持し、`cplat_process_dispose()` で閉じます。閉じても、ジョブの中のプロセスは終了しません。
- 正常に終了した子が残した子孫は、終了させません。子孫を終了させるのは、期限切れ、終了要求の中継、`cplat_process_terminate()` の場合だけです。

#### 同期の実行の期限切れ

`cplat_process_run_sync()` と `cplat_process_run_shell_sync()` は、子孫の管理が有効な場合、期限切れで次の順に処理します。

1. `termination_grace_period` が 0 より大きい場合は、終了を依頼します。Linux はグループへ `SIGTERM` を送り、Windows はグループへ `CTRL_BREAK_EVENT` を送ります。
2. 直接の子の終了を、`termination_grace_period` を上限に待ちます。
3. グループまたはジョブの全体を強制終了します。Linux はグループへ `SIGKILL` を送り、Windows は `TerminateJobObject` を終了コード 1 で呼びます。直接の子が猶予の間に終了した場合も、残った子孫を終了させるために行います。
4. 直接の子の回収を、`CPLAT_PROCESS_TERMINATE_WAIT_MS` (3000[ms]) を上限に待ちます。
5. `CPLAT_ERR_TIMEOUT` を返します。終了コードの格納先は、現在と同じく `EXIT_FAILURE` のままです。

- 関数が戻った時点で、子孫が終了の途中である場合があります。
- 子孫の管理が有効でない `cplat_process_run_sync()` は、現在と同じく、直接の子だけを直ちに強制終了します。

#### cplat_process_terminate()

子孫の管理を有効にして起動したプロセスに対しては、グループまたはジョブの全体を強制終了します。  
直接の子が終了済みでも、残った子孫を終了させるため、グループまたはジョブの全体へ送ります。Linux で該当するプロセスがない場合 (`ESRCH`) は成功とします (Q-043 A)。  
それ以外のプロセスに対する動作は、現在と同じです。終了の完了を待たない点も、現在と同じです。

#### 終了の伝え方

- 通常の終了は、終了コードを格納して `CPLAT_OK` を返します。
- 期限切れは、`CPLAT_ERR_TIMEOUT` を返します。終了要求の中継の後、回収の上限 (`CPLAT_PROCESS_TERMINATE_WAIT_MS`) の間に直接の子を回収できなかった場合も、`CPLAT_ERR_TIMEOUT` を返します (Q-042 A)。
- パイプや pidfd を使えず、子の終了を待てない場合は、10[ms] の間隔で終了を確かめます。値は名前つきの定数にします (Q-044 A)。
- Linux でシグナルにより終了した子の終了コードは、現在と同じく -1 です。シグナルの番号は伝えません。

#### 制約

- Linux で、自分でプロセス グループを抜けた子孫は終了させられません。
- Windows の終了の依頼 (`CTRL_BREAK_EVENT`) は、親とコンソールを共有するプロセスにだけ届きます。サービスなどコンソールを持たない親からは届かず、猶予の後の強制終了だけになります。
- 終了の依頼を無視するプロセスは、猶予の後の強制終了で終了します。
- 子を別のグループに入れるため、端末の Ctrl-C は子へ直接届きません。同期の実行では、次の節の中継で補います。

### 終了要求の中継

#### 対象

- 中継するのは、子孫の管理を有効にした `cplat_process_run_sync()` の待機中と、`cplat_process_run_shell_sync()` の待機中だけです。
- 子孫の管理を有効にしない同期の実行では、中継しません。子は親と同じプロセス グループにいて、端末の Ctrl-C が直接届くためです。
- 非同期の起動 (`cplat_process_start()`) では、中継しません。呼び出し側が、自分の終了要求コールバックから `cplat_process_terminate()` を呼びます。

#### 動作

親が終了要求 (Linux の `SIGINT` と `SIGTERM`、Windows の `CTRL_C_EVENT` などのコンソール制御イベント) を受けると、待機中の同期の実行は、期限切れと同じ手順 (終了の依頼、猶予、強制終了、回収) を直ちに始めます。  
戻り値は、子の終了のしかたに従います。子が回収できた場合は `CPLAT_OK` と終了コード (Linux でシグナルにより終了した場合は -1) です。新しい結果コードは設けません。  
ただし、終了要求コールバックを登録していない親で、親の終了を行う同期の実行は、呼び出し元へ戻りません (「終了要求を受けた後の親の扱い」)。

#### 終了処理との接続

`prod/libsrc/cplat/runtime/shutdown.c` に、中継のための内部の通知を加えます。公開 API は変えません。

- 終了処理のシグナル ハンドラー (`shutdown_signal_handler()`) とコンソール制御ハンドラー (`shutdown_console_ctrl_handler()`) は、既存の処理の前に、中継の通知を行います。
- 通知は、待機中のスレッドを起こす操作だけです (Linux は `eventfd` への書き込み、Windows はイベントのセット)。子への送信と待機は、同期の実行を呼び出したスレッドが行います。
- 中継の通知は、終了要求コールバックの「1 回だけ実行する」という扱いとは独立です。同じプロセスで同期の実行を繰り返しても、そのつど中継できます。
- 子孫の管理を有効にした同期の実行と `cplat_process_run_shell_sync()` は、初めて呼ばれた時点で、終了処理のハンドラー (Linux の `SIGINT` と `SIGTERM` のハンドラー、Windows のコンソール制御ハンドラー) が未設置であれば設置します。設置の方法は、`cplat_shutdown_register()` と `cplat_shutdown_request_register()` が行う準備 (`shutdown.c` の `prepare_shutdown()`) と同じです。
- 既存の終了処理は `signal()` で設置するため、アプリケーションが独自に設置していた `SIGINT` と `SIGTERM` のハンドラーは置き換わります。このことは、API 仕様から参照する「cplat の前提」の文書に記載します。
- `system()` が行う `SIGINT` と `SIGQUIT` の無視、`SIGCHLD` のブロックは行いません。

#### 終了要求を受けた後の親の扱い

中継の後の親の扱いは、終了要求コールバックの登録の有無で分かれます。

Table: 終了要求を受けた後の親の扱い

| 親の状態 | 親の扱い |
| --- | --- |
| 終了要求コールバックを登録している | 既存の動作のとおり、コールバックが呼ばれ、親は動き続けます。待機中の同期の実行は、中継を受けて子の終了 (終了の依頼、猶予、強制終了、回収) を見届けてから、呼び出し元へ戻ります。 |
| 登録していない。中継の対象の同期の実行が待機中である | 親の終了を保留します。待機中の同期の実行が子の終了を見届けた後に、保留した終了要求を既存の手順で処理し、親が終了します (下記)。 |
| 登録していない。中継の対象の同期の実行が待機中でない | 既存の動作のとおり、終了コールバックの実行の後に親が終了します。 |

終了の保留は、次のとおり行います。

- 保留は、中継の対象の同期の実行が 1 つでも待機中である間続きます。複数のスレッドが待機中の場合は、すべての子の終了を見届けた後に親が終了します。
- 親の終了の遅れは、待機中の同期の実行の猶予時間と、強制終了の後の回収の上限 (`CPLAT_PROCESS_TERMINATE_WAIT_MS`) の範囲です。
- 2 回目以降の終了要求は、既存の終了処理と同じく何もしません (`invoke_shutdown_request_callbacks_once()` は 2 回目以降の要求で何もしません)。保留を短くすることはありません。
- 最後に子の終了を見届けた同期の実行は、親が終了するまで呼び出し元へ戻りません。それより先に子の終了を見届けた同期の実行 (複数のスレッドが待機していた場合) は、通常どおり呼び出し元へ戻ります。この扱いは Linux と Windows で同じです。
- **Linux**: 終了処理のシグナル ハンドラーは、保留した終了要求 (シグナルの番号) を記録し、中継の通知を行って戻ります。終了コールバックの実行とシグナルの再送出は、ハンドラーの中では行いません。最後に子の終了を見届けた同期の実行が、呼び出したスレッドの通常の文脈で、既存のハンドラーと同じ手順 (終了コールバックの実行、シグナルの扱いの既定への復帰、同じシグナルの再送出) を行い、親が終了します。
- **Windows の `CTRL_C_EVENT` と `CTRL_BREAK_EVENT`**: コンソール制御ハンドラーは OS が作るスレッドで実行され、戻るまでの時間に上限がありません ([HandlerRoutine](https://learn.microsoft.com/en-us/windows/console/handlerroutine))。ハンドラーは、中継の通知を行った後、待機中の同期の実行がすべて子の終了を見届けるまで待ち、既存の手順 (終了コールバックの実行と、`FALSE` を返して OS の既定の処理に委ねること) を続けます。最後に子の終了を見届けた同期の実行は、ハンドラーへ完了を知らせた後、OS の既定の処理が親を終了させるまで待ちます。

> [!NOTE]
> 親の終了を行う同期の実行を呼び出し元へ戻さないのは、子の終了を見届けた後は既存の手順で終了するという扱いを、呼び出し元の処理を挟まずに満たすためです。Windows でも同じ扱いにするのは、`docs/coding-guideline.md` の「プラットフォーム差異の共通契約」に従い、両方の OS で同じ契約にするためです。

Windows の `CTRL_CLOSE_EVENT`、`CTRL_LOGOFF_EVENT`、`CTRL_SHUTDOWN_EVENT` は、ハンドラーから戻るまでの時間に OS の上限があり、上限を過ぎると OS が親を終了させます ([HandlerRoutine](https://learn.microsoft.com/en-us/windows/console/handlerroutine) の Timeouts)。これらのイベントでは、上の保留の前に、次の判定を行います。

1. ハンドラーは、イベントに対応するシステムのパラメーターを `SystemParametersInfoW` で取得します。値はミリ秒の整数です。
2. 待機中の中継の対象の同期の実行ごとに、「猶予時間 (`termination_grace_period`) + `CPLAT_PROCESS_TERMINATE_WAIT_MS` ≦ 取得した上限 - 余裕」を満たすかを判定します。
3. 満たす実行は、`CTRL_C_EVENT` と同じく保留して、子の終了 (終了の依頼、猶予、強制終了、回収) を見届けます。
4. 満たさない実行は、終了の依頼と猶予なしで、ジョブを直ちに強制終了 (`TerminateJobObject` を終了コード 1 で呼ぶ) します。
5. 満たす実行がすべて子の終了を見届けた後に、既存の手順 (終了コールバックの実行と、`FALSE` を返して OS の既定の処理に委ねること) へ進みます。満たす実行がない場合は、強制終了の後に直ちに既存の手順へ進みます。

Table: イベントと取得するシステムのパラメーター

| イベント | 取得するパラメーター (`uiAction`) | 既定の上限 |
| --- | --- | --- |
| `CTRL_CLOSE_EVENT` | `SPI_GETHUNGAPPTIMEOUT` | 5000[ms] |
| `CTRL_LOGOFF_EVENT` | `SPI_GETWAITTOKILLTIMEOUT` | 5000[ms] |
| `CTRL_SHUTDOWN_EVENT` | SCM へ接続したプロセスは `SPI_GETWAITTOKILLSERVICETIMEOUT`、ほかは `SPI_GETWAITTOKILLTIMEOUT` | サービスのプロセスは 20000[ms]、ほかは 5000[ms] |

- **取得の失敗**: `SystemParametersInfoW` が 0 を返した場合は、すべての実行を「満たさない」として扱い、直ちに強制終了します。保留するのは上限に収まると確かめられた場合だけ、というのが Q-037 の回答の条件で、上限が分からなければ収まることを確かめられないためです。文書の既定値で代える扱いは、回答で選ばれなかった案 C に当たるため採りません。
- **実行ごとの判定**: 判定は、待機中の実行ごとに行います。待機中の実行は並行して子の終了を見届けるため、親の終了の遅れは、満たす実行の中で最も長い「猶予時間 + 回収の上限」です。実行ごとに判定すれば、この遅れは必ず「上限 - 余裕」に収まり、満たす実行にはすべて猶予を与えられます。1 つでも満たさなければ全体を強制終了する扱いは、上限に収まる点で同じですが、猶予を与えられる子を減らすだけで利点がないため採りません。
- **強制終了した実行の戻り**: ハンドラーは、直ちに強制終了した実行の回収を待ちません。その実行は、回収の後、親の終了より先であれば通常どおり呼び出し元へ戻り、戻る前に親が終了すれば親とともに終了します。「最後に子の終了を見届けた同期の実行は戻らない」という扱いは、ハンドラーが待つ実行 (満たす実行) にだけ当てはまります。
- **User32.dll**: `SystemParametersInfoW` は `User32.dll` の関数です。`gdi32.dll` または `user32.dll` を読み込んだコンソール アプリケーションのハンドラーは `CTRL_LOGOFF_EVENT` と `CTRL_SHUTDOWN_EVENT` で呼ばれませんが ([SetConsoleCtrlHandler](https://learn.microsoft.com/en-us/windows/console/setconsolectrlhandler))、cplat はすでに `Shell32.lib` をリンクしています (`prod/libsrc/cplat/runtime/elevated_process.c` の 77 行目)。`User32.lib` のリンクを加えても、cplat を使うプロセスが受け取るイベントは変わらない前提です (「未確認の事項」)。

- **差し引く余裕**: 判定では、取得した上限から固定の 1000[ms] を差し引きます ([Q-039](261204-managed-system-discussion.md#q-039-時間の上限に収まるかの判定で差し引く余裕) の回答 A)。値は `shutdown.c` の名前つきの定数で定義します。判定の式は「猶予時間 + 回収の上限 ≦ 取得した上限 - 1000[ms]」です。
- **`CTRL_SHUTDOWN_EVENT` で取得するパラメーター**: 同じプロセスで `cplat_service_run()` が SCM のディスパッチャーへの接続に成功している場合は `SPI_GETWAITTOKILLSERVICETIMEOUT`、それ以外は `SPI_GETWAITTOKILLTIMEOUT` を取得します ([Q-040](261204-managed-system-discussion.md#q-040-ctrl_shutdown_event-で取得する上限) の回答 A)。 接続の記録は `service_main` の先頭で行い、ディスパッチャーが戻った後も保ちます (Q-046 A)。

終了を保留している間の新しい実行は、次のとおり扱います。

- 終了要求コールバックを登録していない親が終了要求を受けてから、親が終了するまでの間に、ほかのスレッドが中継の対象の同期の実行を新しく呼んだ場合は、起動せずに `CPLAT_ERR_CANCELED` を返します。この間には、保留の間と、Windows の時間の上限があるイベントで直ちに強制終了してから既存の手順へ進む間の両方を含みます。どちらも親の終了が決まっていて、起動した子が終了の依頼も強制終了も受けずに残るおそれがある点で同じためです。
- 待機中の一覧への登録と、終了要求を受けたかの判定は、不可分に行います。登録する側は排他ロックの中で判定と登録を行い、ロックを取れない Linux のシグナル ハンドラーとの間は、待機中の数と「親の終了が決まった」ことを 1 語にまとめた比較交換で順序を定めます。終了要求を受けるのとほぼ同時に新しい実行が始まった場合も、必ず子を起動せずに `CPLAT_ERR_CANCELED` を返します (Q-045 B)。
- 保留は延びません。終了コードの格納先は、`cplat_process_run_sync()` が起動の前に設定する `EXIT_FAILURE` のままです (`process.c` の 1139 行目と同じ扱い)。
- 中継の対象でない同期の実行と `cplat_process_start()` は、既存の動作のままです。終了要求コールバックを登録している親では、終了を保留しないため、新しい実行も通常どおり起動します。

### 標準出力と標準エラー出力の取り込み

- `stdout_spec` または `stderr_spec` の `mode` に `CPLAT_PROCESS_STDIO_CALLBACK` を指定すると、cplat がパイプを作り、子の出力を `output_fn` へ実行中に順次渡します。
- 使えるのは、同期の実行 (`cplat_process_run_sync()` と `cplat_process_run_shell_sync()`) だけです。
- 次の場合は、起動せずに `CPLAT_ERR_INVALID_ARGUMENT` を返します。
    - `cplat_process_start()` に `CALLBACK` を指定した場合。
    - `stdin_spec` に `CALLBACK` を指定した場合。
    - `CALLBACK` を指定して `output_fn` が NULL の場合。
- コールバックは、同期の実行を呼び出したスレッドから呼びます。
- `data` は、子が書き込んだバイト列を変換せずに渡します。1 回に渡す範囲は、子の書き込みの単位と一致しません。標準出力と標準エラー出力の間の順序は保証しません。
- cplat は出力をため込みません。出力の量に上限はありません。
- 直接の子が終了した後は、パイプに残った出力を読み切ってから戻ります。子孫がパイプの書き込み側を開いたまま残る場合に備え、読み切りは `CPLAT_PROCESS_TERMINATE_WAIT_MS` を上限とします。
- 非同期の起動で出力を受け取る場合は、既存の `CPLAT_PROCESS_STDIO_NATIVE_HANDLE` を使います。

### シグナルの設定

`system()` が待機中に行うシグナルの設定変更 (`SIGINT` と `SIGQUIT` の無視、`SIGCHLD` のブロック) は行いません。  
このことと、「終了処理との接続」に記載したハンドラーの設置は、「cplat の前提」の文書に記載します。`cplat_process_run_shell_sync()` と `cplat_process_run_sync()` の API 仕様 (公開ヘッダーの Doxygen コメント) には、要点の 1 文とこの文書への参照だけを書き、記載を重複させません。

### service_linux.c の置き換え

対象は、`prod/libsrc/cplat/service/service_linux.c` の次の 2 か所です。

- `run_command()` (764 行目。772 行目で `cplat_process_run_sync()` を無期限で呼ぶ)。呼び出しは 5 か所です (556 行目と 638 行目の `daemon-reload`、564 行目の `enable`、616 行目の `stop`、618 行目の `disable`)。
- `get_systemd_major_version()` (820 行目。826 行目で `popen("systemctl --version", "r")` を呼ぶ)。

置き換えの内容は次のとおりです。

- `run_command()` は、`termination_scope` に `DESCENDANTS` を指定し、有限の期限と猶予時間で `cplat_process_run_sync()` を呼びます。
- `get_systemd_major_version()` は、`popen()` をやめ、`stdout_spec` に `CALLBACK` を指定した `cplat_process_run_sync()` で、出力の 1 行目を固定長のバッファーへ受け取ります。期限と猶予時間は `run_command()` と同じ扱いです。
- 期限切れは、外部コマンドの失敗と同じ経路で扱います。`run_command()` は、期限切れをエラーのトレースへ記録して -1 を返します。呼び出し元の処理は変えません。
    - 登録 (`daemon-reload`、`enable`) は、現在と同じく `CPLAT_ERR_UNKNOWN` を返します。
    - 登録の解除の `stop` は、現在と同じく失敗を無視して続けます。`disable` と `daemon-reload` は、現在と同じく警告を記録して続けます。
    - `get_systemd_major_version()` は、現在の失敗の扱いと同じく -1 を返します。

期限と猶予時間の値は、次のとおりです。値は、`service_linux.c` の名前つきの定数として定義し、`stop` とそれ以外で分けます。

Table: systemctl の実行の期限と猶予時間

| コマンド | 期限 | 期限切れの後の猶予時間 |
| --- | --- | --- |
| `systemctl stop` | 200 秒 | 5 秒 |
| `systemctl daemon-reload`、`enable`、`disable`、`--version` | 30 秒 | 5 秒 |

- `systemctl stop` は、`--no-block` を付けないため、停止のジョブの完了まで待ちます ([systemctl(1)](https://www.freedesktop.org/software/systemd/man/latest/systemctl.html))。cplat が生成する unit は `TimeoutStartSec=` と `TimeoutStopSec=` を書かないため、停止の上限は systemd の既定の `DefaultTimeoutStopSec=` (90 秒。`prod/libsrc/cplat/service/service_linux_events.c` の `SVC_SYSTEMD_DEFAULT_TIMEOUT_STOP_MS`) に従い、上限を過ぎると systemd は `SIGKILL` を送ってさらに待ちます ([systemd.kill(5)](https://www.freedesktop.org/software/systemd/man/latest/systemd.kill.html))。`stop` の期限は、正常な停止を打ち切らないように、この既定の上限の 2 倍に余裕を加えた値にしています。
- ほかのコマンドは unit の起動と停止を待たないため、短い期限で D-Bus や systemd の不調を早く検出します。
- 猶予時間は、期限切れの後に `systemctl` へ終了を依頼してから強制終了するまでの時間です。`systemctl` は `SIGTERM` で終了するため、短い値にしています。
- 値と根拠は、定数のコメントに記載します。

> [!NOTE]
> 期限切れを外部コマンドの失敗と同じ経路で扱うのは、いまの `run_command()` が、`cplat_process_run_sync()` の `CPLAT_OK` 以外の結果をすべて失敗 (-1) として呼び出し元へ返しているためです。期限切れの `CPLAT_ERR_TIMEOUT` も、この経路にそのまま入ります。置き換えの範囲は実行の手段と期限の追加で、`cplat_service_install()` と `cplat_service_uninstall()` の戻り値と処理の流れは変えません。期限切れと実行の失敗は、トレースの文面で区別します。

### cplat の前提の文書

cplat の前提を 1 つの文書にまとめます。`app/cplat/docs/prerequisites.md` を新設し、題名は「cplat の前提」とします。  
前提とする環境 (対応する OS と最小の版など) と、cplat を使うアプリケーションへの制約 (シグナル ハンドラーなど) を、同じ文書の別の節に書きます。

> [!NOTE]
> 文書を 1 つにまとめ、名前を「cplat の前提」とするのは、前提とする環境とアプリケーションへの制約の両方を 1 か所で示し、名前と内容を一致させるためです。`docs/platform-requirements.md` は作りません。
>
> `prod/libsrc/cplat/console/README.md` の Windows の版の前提をこの文書への参照に置き換えることは、既存の散らばった前提の記載をこの文書への参照に置き換える方針の 1 件です。

骨子は次のとおりです。

- **概要**: この文書の役割 (cplat 全体の前提を 1 か所にまとめる) と、機能ごとの前提を追記する規則。
- **前提とする環境**
    - **対応する OS と最小の版**: 機能ごとの前提を表で示します。
        - コンソールの UTF-8 の扱い: Windows 10 1903 以降。根拠は、`prod/libsrc/cplat/console/README.md` の 155 行目 (「Windows 10 1903 未満はサポート対象外です。」) と、`framework/makefw/docs/windows-utf8-console.md` の 16 行目 (アプリケーション マニフェストの `activeCodePage=UTF-8`) です。
        - 子孫の管理: Windows 10 と Windows Server 2016 以降。根拠は、属性リストのジョブの指定 (`PROC_THREAD_ATTRIBUTE_JOB_LIST`) です。
        - Linux: いまの文書とコードに根拠のある前提だけを記載します (次項)。
    - **C ランタイムとライブラリ**:
        - glibc 2.28 でも動作すること。根拠は、`docs/api-cheatsheet.md` の 461 行目と 479 行目、`process.c` の `cplat_process_get_tid()` と `SYS_pidfd_open` のコメントです。
        - systemd の開発パッケージ (`docs/link-policy.md` の 43 行目の記載への参照)。
    - **確認していない環境**: Windows 11 以外の版での実機確認は行っていないこと。
- **アプリケーションへの制約**
    - **シグナル ハンドラー**
        - cplat がハンドラーを設置する条件: `cplat_shutdown_register()` または `cplat_shutdown_request_register()` を初めて呼んだ時点と、子孫の管理を有効にした同期の実行または `cplat_process_run_shell_sync()` を初めて呼んだ時点。設置するのは、Linux の `SIGINT` と `SIGTERM` のハンドラー、Windows のコンソール制御ハンドラーです。設置は 1 回だけで、外しません。
        - アプリケーションの独自のハンドラーとの関係: Linux では `signal()` で設置するため、先に設置していた `SIGINT` と `SIGTERM` のハンドラーは置き換わります。cplat の設置の後にアプリケーションが設置し直すと、cplat の終了処理と中継は働きません。
        - 終了要求を受けた後の動作: 終了要求コールバックの登録の有無による違い (登録があれば親は動き続ける。なければ終了コールバックの後に親が終了する。中継の対象の同期の実行の待機中は、子の終了を見届けるまで親の終了を保留する) と、保留による親の終了の遅れの範囲。
        - `system()` との違い: 子プロセスの実行中に、`SIGINT` と `SIGQUIT` の無視、`SIGCHLD` のブロックを行わないこと。
        - 上記以外に cplat がシグナルを扱う箇所の一覧。初版には、いまのコードで確かめた 2 件を記載します。対話的プロンプトは、入力の間だけ `SIGWINCH` のハンドラーを `sigaction()` で設置します (`prod/libsrc/cplat/prompt/prompt_linux.c` の 105 行目)。サービスは、Linux で `pthread_sigmask()` によりシグナルをブロックします (`prod/libsrc/cplat/service/service_linux.c` の 181 行目)。記載の範囲は、実装の際に全体を検索して確定します。

既存の記載は、次のとおりこの文書への参照にします。

- `docs/api-cheatsheet.md` の 461 行目と 479 行目: glibc の版への言及を、この文書へのリンクに置き換えます。
- `docs/account-session-manual-verification.md` の 36 行目: 手順の前提 (ドメインに参加していない PC) は残し、OS の版はこの文書へのリンクにします。
- `prod/libsrc/cplat/console/README.md` の 155 行目: 「Windows 10 1903 未満はサポート対象外です。」を、この文書へのリンクに置き換えます。
- `docs/README.md` の文書一覧と、`docs/functional-spec/runtime.md` の「前提と制約」から参照します。
- `prod/include/cplat/runtime/shutdown.h` と `prod/include/cplat/runtime/process.h` の Doxygen コメントは、ハンドラーの設置について要点の 1 文とこの文書への参照だけを書きます。

`framework/makefw/docs/windows-utf8-console.md` は、makefw の文書で、Windows 10 1903 以降とする理由の説明です。変更せず、この文書から参照します。

Linux のディストリビューションやカーネルの最小の版は、いまの文書とコードに記載がないため、初版には書きません (「未確認の事項」)。

### 機能仕様の更新

`docs/functional-spec/runtime.md` を、実装より先に更新します。関数名、型名、実装方式は書きません。

- **機能要件**: 行を追加します (要件 ID は `CPLAT-RUNTIME-FUNC-020` から。UUID を新しく振ります)。
    - 子プロセスを子孫ごと終了させること。
    - 強制終了の前に終了を依頼し、猶予を与えること。
    - OS が直接実行できないファイルと、コマンド文字列を、シェル経由で実行すること。
    - 子プロセスの標準出力と標準エラー出力を、実行中に呼び出し元へ受け渡すこと。
    - 同期の実行の待機中に受けた終了要求を、子プロセスへ中継すること。
- **プロセスと権限昇格**: 上記の振る舞いと、プラットフォーム差 (Linux のグループを抜けた子孫、Windows のコンソールの共有、バッチ ファイルの引数の制限、`system()` のシグナルの設定を再現しないこと) を記載します。
- **適用範囲外**: 178 行目の「標準入出力のリダイレクトと子プロセスとの対話 (権限昇格したプロセスの出力の受け渡しを除く)」を、「子プロセスの標準入力への書き込みと対話」に改めます。「グループを抜けた子孫の終了」「終了の理由の詳細の通知」を加えます。
- **前提と制約**: `prerequisites.md` への参照と、子孫の管理に関する制約を加えます。

### テスト

#### testfw へ追加する mock

新しく呼ぶ OS の関数のうち、testfw に mock がないものを加えます。追加は create-testfw-mock スキルと `framework/testfw/docs/how-to-mock.md` に従います。

Table: testfw へ追加する mock

| 関数 | 宣言を加えるヘッダー | 実装 (新規) |
| --- | --- | --- |
| `CreateJobObjectW`、`AssignProcessToJobObject`、`TerminateJobObject` | `include/mock_windows.h` | `libsrc/mock_libc/mock_<関数名>.cc` |
| `GenerateConsoleCtrlEvent`、`ResumeThread` | 同上 | 同上 |
| `CreatePipe`、`GetSystemDirectoryW`、`CreateEventW`、`WaitForMultipleObjects` | 同上 | 同上 |
| `SystemParametersInfoW` | `include/mock_windows.h` | 同上。実関数への委譲のため、`User32.lib` をリンクします |
| `setpgid` | `include/mock_unistd.h` | 同上 |

- mock がすでにある関数 (`kill`、`pipe`、`read`、`poll`、`fork`、`execve`、`waitpid`、`eventfd`、`CreateProcessW`、`CreateProcessAsUserW`、`CreateProcessWithTokenW`、`CreateProcessWithLogonW`、`TerminateProcess`、`UpdateProcThreadAttribute`、`InitializeProcThreadAttributeList`、`ReadFile`、`SetEvent`、`CloseHandle`、`WaitForSingleObject`) は、そのまま使います。
- 実装で呼ぶ関数がこの表から増減した場合は、同じ規則で加えます。未注入時は実関数へ委譲します。

#### cplat の単体テスト

- `test/src/libcplatTest/runtime/processTest/processTest.cc` (現在 5124 行、テスト 86 件) に、次を加えます。
    - 実プロセスを起動するテスト (Linux と Windows の双方): 期限切れの後に孫が残らないこと、終了の依頼で子が後始末をしてから終了すること、依頼を無視する子が猶予の後に強制終了されること、シェル経由の実行、文字列の入口、出力の取り込み、終了要求の中継。
    - mock を使うテスト: ジョブの作成、割り当て、再開、`setpgid`、パイプの作成の失敗の経路と、OS の関数を呼ぶ順序。
    - 終了の保留の間に新しく呼ばれた中継の対象の同期の実行が、起動せずに `CPLAT_ERR_CANCELED` を返すこと (Linux と Windows の双方)。
    - Windows のバッチ ファイル: 拒否する文字を含む引数がエラーになること、許可する文字がそのまま届くこと、`shell_route` が `NEVER` の場合に `CPLAT_ERR_UNSUPPORTED` になること。
- `test/src/libcplatTest/runtime/shutdownTest/` に、中継の通知のテストと、終了の保留のテストを加えます。終了の保留のテストは、既存のテストと同じく `EXPECT_EXIT` の子プロセスを親の役にし、終了要求コールバックを登録しないまま中継の対象の同期の実行の待機中に終了要求を受けさせて、子の終了の後に親が同じシグナル (Windows は OS の既定の処理) で終了することを確かめます。
- Windows の時間の上限があるコンソール制御イベントの判定は、`SystemParametersInfoW` の mock で上限の値と失敗を与え、上限に収まる経路 (終了の依頼と猶予を与える)、収まらない経路 (終了の依頼なしで直ちに強制終了する)、取得に失敗した経路と、イベントごとに取得するパラメーターを確かめます。
- `test/src/libcplatTest/service/serviceLinuxTest/serviceLinuxTest.cc` を更新します。`systemctl --version` の取得が `mock_cplat` の `cplat_process_run_sync()` を通るようになるため、呼び出し回数の期待値と、期限切れの経路を追加します。`cplat_process_run_sync()` へ渡す期限と猶予時間が、`stop` で 200 秒と 5 秒、ほかのコマンドで 30 秒と 5 秒であることを確かめます。
- `test/src/libcplatTest/exportTest/exportTest.cc` の `CPLAT_EXPORT_TABLE_COMMON` に、`cplat_process_run_shell_sync` を加えます。
- `mock_cplat` に `cplat_process_run_shell_sync` の mock を加えます (create-mock-cplat-mock スキル)。
- 新しく書くテストのコメントのタグは、その時点で有効な testfw の規則に従います。

### 実装の段階分け

コミットは、次の単位に分けます。各段階の末尾で、その段階の局所テストを通します。

Table: 実装の段階とコミットの単位

| 段階 | リポジトリ | 内容 | 主な検証 |
| --- | --- | --- | --- |
| 1 | framework/testfw | mock の追加 | testfw の局所テスト (Linux)。Windows のビルドは CI |
| 2 | app/cplat | `docs/prerequisites.md` の新設 (前提とする環境の節と、既存の終了処理についてのシグナル ハンドラーの節) と、既存の記載 (`console/README.md` を含む) の参照への置き換え、`shutdown.h` の Doxygen コメントからの参照 | `text_style_jp.py`、リンクの確認 |
| 3 | app/cplat | `docs/functional-spec/runtime.md` の更新 | `text_style_jp.py` |
| 4 | app/cplat | 子孫の管理と段階的な終了 (`process.h`、`process.c`、`processTest`、`api-cheatsheet.md`) | processTest (Linux)。Windows は段階 8 でまとめて依頼 |
| 5 | app/cplat | シェルへの回送、バッチ ファイルの規則、文字列の入口 (`mock_cplat`、`exportTest` を含む) | processTest、exportTest (Linux) |
| 6 | app/cplat | 出力の取り込み | processTest (Linux) |
| 7 | app/cplat | 終了要求の中継と、終了要求コールバックを登録していない親の終了の保留 (`shutdown.c` を含む。Windows の時間の上限があるイベントの判定と、保留の間の新しい実行の扱いを含む)。`docs/prerequisites.md` のシグナル ハンドラーの節に、中継の対象の同期の実行による設置と、終了の保留を追記 | processTest と終了処理のテスト (Linux) |
| 8 | app/cplat | `service_linux.c` の置き換えと `serviceLinuxTest` | serviceLinuxTest (Linux)。Windows 側のセッションで cplat のテスト全体 |
| 9 | ルート | サブモジュールの参照の更新。`cplat_process_options` を使う app の再ビルドの確認 | `app/process-orchestration-sample` の局所テスト、CI |

- 段階 4 から 7 は、すべて `process.h` と `process.c` を変えるため、直列に進めます。
- `mock_cplat.h` を変えた後は、cplat を `make` してから、cplat を利用する app のテストを行います。

## 書き込み先のファイル

### framework/testfw (サブモジュール)

- `include/mock_windows.h`
- `include/mock_unistd.h`
- `libsrc/mock_libc/mock_CreateJobObjectW.cc`、`mock_AssignProcessToJobObject.cc`、`mock_TerminateJobObject.cc`、`mock_GenerateConsoleCtrlEvent.cc`、`mock_ResumeThread.cc`、`mock_CreatePipe.cc`、`mock_GetSystemDirectoryW.cc`、`mock_CreateEventW.cc`、`mock_WaitForMultipleObjects.cc`、`mock_SystemParametersInfoW.cc`、`mock_setpgid.cc` (新規)
- mock のクラスの既定の動作を定義する既存のソース (`libsrc/mock_libc/` の該当のファイル。実装の際に特定します)
- `docs/how-to-mock.md` (対象の関数の一覧に追記が要る場合だけ)

### app/cplat (サブモジュール)

- `prod/include/cplat/runtime/process.h`
- `prod/libsrc/cplat/runtime/process.c`
- `prod/libsrc/cplat/runtime/shutdown.c` (Windows は `User32.lib` のリンクを加える) と、中継の通知の内部ヘッダー (`prod/include_internal/cplat/runtime/` に新規。ファイル名は実装の際に定めます)
- `prod/libsrc/cplat/service/service_linux.c`
- `test/include/mock_cplat.h`
- `test/libsrc/mock_cplat/mock_cplat.cc`
- `test/libsrc/mock_cplat/runtime/mock_cplat_process_run_shell_sync.cc` (新規)
- `test/src/libcplatTest/exportTest/exportTest.cc`
- `test/src/libcplatTest/runtime/processTest/processTest.cc`、`process.inject.c`、`process.inject.h`、`makepart.mk`
- `test/src/libcplatTest/runtime/shutdownTest/` のテスト (ファイル名は実装の際に特定します)
- `test/src/libcplatTest/service/serviceLinuxTest/serviceLinuxTest.cc`
- `docs/prerequisites.md` (新規)
- `docs/functional-spec/runtime.md`
- `docs/api-cheatsheet.md`
- `docs/README.md`
- `docs/account-session-manual-verification.md`
- `prod/libsrc/cplat/console/README.md` (155 行目の参照への置き換え)
- `prod/include/cplat/runtime/shutdown.h` (Doxygen コメントに、ハンドラーの設置の要点と「cplat の前提」の文書への参照を追加)

`test/src/libcplatTest/` の各テスト ディレクトリにある `process.c`、`service_linux.c` などは、`TEST_SRCS` と `ADD_SRCS` が引き込むビルドの成果物です。手で変更しません。

### ルートのリポジトリ

- サブモジュール `app/cplat` と `framework/testfw` の参照
- `app/process-orchestration-sample` のソースは変更しません。`prod/src/cmd/orchestrator-parent/main.c` の 636 行目で `cplat_process_options` を `memset()` でゼロ初期化しているため、再ビルドだけで足ります。

## 並行する案件との関係とコミットの順序

前提として、いまのイテレーションの案件 (261205-makefw-windows-long-path、261205-blank-line-migration) の完了とコミットの後に着手します。

### cplat への書き込みの順序

この案件が先頭です。後続は次の順です。

1. 261204-managed-system (この案件)
2. 261205-porter-test-diagnostics の、cplat のテスト ファイルの分割と改名
3. 261205-test-tag-placement の、cplat への適用
4. 261205-service-dispatcher-testfw-mock
5. 261205-process-orchestration-sample-backlog-phase3 の、`cplat_ipc` の新設
6. 261205-systemd-live-verification の手順書

重なるファイルと制約は次のとおりです。

- **processTest.cc と serviceLinuxTest.cc**: この案件がテストを追加し、既存のテストの期待値を変えます。porter-test-diagnostics によるテスト ファイルの分割は、この案件の段階 8 のコミットの後に行います。先に分割すると、この案件の追加先のファイルが変わります。分割を先に行う必要が生じた場合は、この案件の「書き込み先のファイル」を分割後のファイル名へ読み替えます。
- **コメントのタグ**: test-tag-placement のタグの一括の移動は、この案件の後です。この案件が追加するテストは、追加の時点で有効な規則で書き、一括の移動の対象に含めます。
- **service_linux.c**: この案件が `systemctl` の実行に期限を加えます。systemd-live-verification の手順書は、この案件の後の動作を前提に書きます。
- **process.h と process.c**: process-orchestration-sample-backlog-phase3 は、`cplat_process_start()` の利用側です。`cplat_process_options` の大きさが変わるため、この案件の後に再ビルドします。

### testfw への書き込みの順序

1. 261204-managed-system (この案件。段階 1)
2. 261205-porter-test-diagnostics
3. 261205-test-tag-placement
4. 261205-test-hang-and-bin-test-skip
5. 261205-service-dispatcher-testfw-mock

- **mock_windows.h**: service-dispatcher-testfw-mock も、同じヘッダーへ mock を加えます。この案件の段階 1 を先にコミットし、相手はその後に追記します。同時に編集しません。
- testfw の mock のヘッダーを変えた後は、testfw を `make` してから、利用側の app のテストを行います。

### 並行して進められる範囲

段階 2 (文書の新設) と段階 3 (機能仕様) は、ほかの案件のファイルと重なりません。  
同じサブモジュールへの書き込みとなるため、コミットは上記の順序に従います。

## 知見の反映計画

Table: 永続的に必要な知見の反映先

| 知見 | 反映先 |
| --- | --- |
| cplat がシグナル ハンドラーを設置する条件、アプリケーションの独自のハンドラーとの関係、`system()` のシグナルの設定を再現しないこと | `docs/prerequisites.md` の「シグナル ハンドラー」の節。`process.h` と `shutdown.h` の Doxygen コメントは、要点の 1 文とこの文書への参照だけ |
| 子孫の管理の制約 (Linux のグループを抜けた子孫、Windows のコンソールの共有、回収を待つ範囲) | `process.h` の Doxygen コメント、`docs/functional-spec/runtime.md` |
| Windows の起動経路ごとのジョブへの入れ方と、`CreateProcessWithTokenW` が属性リストのジョブの指定を受け付けないこと | `process.c` のコメント (根拠の URL を `see:` で記載) |
| `TerminateJobObject` が終了の完了を待たないこと、グループの先頭でない PID への `CTRL_BREAK_EVENT` は届かないこと | `process.c` のコメント |
| バッチ ファイルの引数で拒否する文字の集合と、その理由 (CVE-2024-24576) | `process.h` の Doxygen コメント、`process.c` のコメント (`see:` で出典) |
| シェルを固定のパスにする理由 (`COMSPEC` に従わない) | `process.c` のコメント、`docs/api-cheatsheet.md` |
| `system()`、`popen()` の置き換え先 | `docs/api-cheatsheet.md` の「モジュール / プロセス情報」の表 |
| 対応する OS の最小の版 (機能ごと) と、その根拠 | `docs/prerequisites.md` の「前提とする環境」の節 |
| `systemctl` の実行の期限と猶予時間の値 (`stop` は 200 秒、ほかは 30 秒、猶予は 5 秒) と根拠 | `service_linux.c` の定数のコメント (`see:` で `systemctl(1)` と `systemd.kill(5)` の URL) |
| 終了要求コールバックを登録していない親が、中継の対象の同期の実行の待機中に終了を保留すること、保留による親の終了の遅れの範囲 | `docs/prerequisites.md` の「シグナル ハンドラー」の節。`shutdown.c` のコメント (Windows のハンドラーが待てる根拠として、HandlerRoutine の URL を `see:` で記載) |
| Windows の時間の上限があるコンソール制御イベントで、上限に収まる場合だけ保留し、収まらない場合と取得に失敗した場合は直ちに強制終了すること。保留の間に新しく呼ばれた中継の対象の同期の実行が `CPLAT_ERR_CANCELED` を返すこと | `docs/prerequisites.md` の「シグナル ハンドラー」の節。`process.h` の Doxygen コメント (`CPLAT_ERR_CANCELED` の戻り値)。`shutdown.c` のコメント (イベントとパラメーターの対応の根拠として HandlerRoutine の URL、`User32.dll` の読み込みとイベントの受け取りの関係の根拠として SetConsoleCtrlHandler の URL を `see:` で記載) |

検討の経緯、試作プログラムの結果の一覧、見送った案は、正本の文書とコードのコメントへ書きません。

## 受入条件

検証の手段は、次の 3 つです。

- **Linux**: WSL での局所テスト (`app/cplat` と `framework/testfw` の該当のテスト) と、`.warn` の確認。
- **Windows**: Windows 側のセッションへの依頼。cplat のテスト全体は約 2 時間です。段階 8 の後に 1 回、まとめて依頼します。
- **CI**: Linux と Windows のジョブ、警告のまとめ (注釈と `*-warns`)。

Table: 受入条件と検証の手段

| ID | 受入条件 | Linux | Windows | CI |
| --- | --- | --- | --- | --- |
| AC-01 | ゼロ初期化した `cplat_process_options` での既存のテスト (processTest の既存の 86 件) が、Windows のバッチ ファイルに関するものを除き、期待値を変えずに成功する | ○ | ○ | ○ |
| AC-02 | 子孫の管理を有効にした同期の実行で、期限切れの後に孫プロセスが残らない (実プロセス) | ○ | ○ | ○ |
| AC-03 | 猶予時間が 0 より大きい場合、終了の依頼を受けた子が後始末をしてから終了し、関数は `CPLAT_ERR_TIMEOUT` を返す (実プロセス) | ○ | ○ | ○ |
| AC-04 | 終了の依頼を無視する子が、猶予の後に強制終了される (実プロセス) | ○ | ○ | ○ |
| AC-05 | 子孫の管理を有効にしたプロセスへの `cplat_process_terminate()` で、孫プロセスも終了する (実プロセス) | ○ | ○ | ○ |
| AC-06 | Linux で、`shell_route` を有効にすると `#!` 行のないスクリプトが `/bin/sh` 経由で実行され、無効では終了コード 127 になる | ○ | - | ○ |
| AC-07 | Windows で、`shell_route` を有効にするとバッチ ファイルが固定の `cmd.exe` 経由で実行され、無効では `CPLAT_ERR_UNSUPPORTED` になる | - | ○ | ○ |
| AC-08 | Windows で、拒否する文字を含む引数をバッチ ファイルへ渡すと、起動せずに `CPLAT_ERR_INVALID_ARGUMENT` になる。引数 `a" & echo INJECTED & rem` でコマンドが実行されない | - | ○ | ○ |
| AC-09 | Windows で、環境変数 `COMSPEC` を別のプログラムに変えても、システム ディレクトリの `cmd.exe` が使われる | - | ○ | ○ |
| AC-10 | `cplat_process_run_shell_sync()` で、パイプを含むコマンド文字列が実行でき、期限切れでパイプの両側のプロセスが残らない (実プロセス) | ○ | ○ | ○ |
| AC-11 | 出力の取り込みで、標準出力と標準エラー出力がそれぞれのストリームの指定でコールバックへ届く。64 KiB を超える出力でも止まらない | ○ | ○ | ○ |
| AC-12 | `cplat_process_start()` に `CALLBACK` を指定すると `CPLAT_ERR_INVALID_ARGUMENT` になる | ○ | ○ | ○ |
| AC-13 | 同期の実行の待機中に親が終了要求を受けると、子へ終了の依頼が届く。子孫の管理を有効にしない同期の実行では中継しない | ○ | ○ | ○ |
| AC-14 | 新しく呼ぶ OS の関数 (ジョブの作成、割り当て、再開、`setpgid`、パイプの作成) の失敗の経路が、testfw の mock を使う単体テストで確かめられている | ○ | ○ | ○ |
| AC-15 | Windows の `CreateProcessWithLogonW` の経路と子孫の管理の組み合わせが、起動せずに `CPLAT_ERR_UNSUPPORTED` になる (mock) | - | ○ | ○ |
| AC-16 | Windows の `CreateProcessWithTokenW` の経路で、一時停止、割り当て、再開の順に OS の関数が呼ばれ、割り当ての失敗でプロセスが終了させられる (mock) | - | ○ | ○ |
| AC-17 | `service_linux.c` に `popen()` の呼び出しがなく、`systemctl` の実行がすべて有限の期限を持つ。期限は `stop` が 200 秒、ほかが 30 秒、猶予時間は 5 秒で、名前つきの定数で定義されている。期限切れが外部コマンドの失敗と同じ経路で扱われる (serviceLinuxTest) | ○ | - | ○ |
| AC-18 | エクスポート テストが、`cplat_process_run_shell_sync` を含めて成功する | ○ | ○ | ○ |
| AC-19 | `mock_cplat` に `cplat_process_run_shell_sync` の mock があり、既定で実関数へ委譲する | ○ | ○ | ○ |
| AC-20 | `docs/prerequisites.md` があり、前提とする環境の節とシグナル ハンドラーの節を含む。`docs/README.md`、`docs/functional-spec/runtime.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md`、`prod/libsrc/cplat/console/README.md` から参照されている | ○ | - | ○ |
| AC-21 | `docs/functional-spec/runtime.md` に、追加した機能要件の行 (要件 ID と UUID つき) と、適用範囲外、前提と制約の更新がある | ○ | - | - |
| AC-22 | `process.h` と `shutdown.h` の Doxygen コメントが、ハンドラーの設置について `docs/prerequisites.md` を参照し、設置の条件と独自のハンドラーとの関係の説明を重複して持たない。`process.h` に子孫の管理の制約の記載がある | ○ | - | - |
| AC-23 | `docs/api-cheatsheet.md` が、追加した公開関数、型、項目と一致している | ○ | - | - |
| AC-24 | `app/process-orchestration-sample` が、ソースの変更なしでビルドでき、局所テストが成功する | ○ | - | ○ |
| AC-25 | 変更した範囲の `.warn` に、この変更に起因する警告がない。CI の警告のまとめに新しい警告がない | ○ | ○ | ○ |
| AC-26 | 変更した Markdown が `text_style_jp.py --dry-run` で指摘なしになる | ○ | - | - |
| AC-27 | `docs/prerequisites.md` のシグナル ハンドラーの節が、設置の条件 (終了処理の登録と、中継の対象の同期の実行)、独自のハンドラーが置き換わること、終了要求を受けた後の動作 (終了の保留を含む)、`system()` のシグナルの設定を再現しないことを記載している。`docs/platform-requirements.md` が作られていない | ○ | - | - |
| AC-28 | Windows の版の前提 (Windows 10 1903 以降、子孫の管理は Windows 10 と Windows Server 2016 以降) の記載が `docs/prerequisites.md` の 1 か所にあり、`console/README.md`、`api-cheatsheet.md`、`account-session-manual-verification.md` に同じ前提の重複した記載が残っていない | ○ | - | - |
| AC-29 | 終了要求コールバックを登録していない親が、中継の対象の同期の実行の待機中に終了要求 (Linux の `SIGINT` と `SIGTERM`、Windows の `CTRL_C_EVENT` と `CTRL_BREAK_EVENT`) を受けると、子と孫の終了 (終了の依頼、猶予、強制終了、回収) の後に、親が既存の手順 (終了コールバックの実行の後、Linux は同じシグナル、Windows は OS の既定の処理) で終了する。終了コールバックが 1 回だけ実行され、孫が残らない (実プロセス) | ○ | ○ | ○ |
| AC-30 | 終了要求コールバックを登録している親は、中継の対象の同期の実行の待機中に終了要求を受けても動き続け、同期の実行は子の終了を見届けてから戻る (実プロセス) | ○ | ○ | ○ |
| AC-31 | Windows で、終了要求コールバックを登録していない親が、中継の対象の同期の実行の待機中に `CTRL_CLOSE_EVENT`、`CTRL_LOGOFF_EVENT`、`CTRL_SHUTDOWN_EVENT` を受けると、イベントに対応するパラメーター (`CTRL_SHUTDOWN_EVENT` は、SCM へ接続したプロセスでは `SPI_GETWAITTOKILLSERVICETIMEOUT`、ほかでは `SPI_GETWAITTOKILLTIMEOUT`) が `SystemParametersInfoW` で取得される。上限に収まる場合 (猶予時間 + 回収の上限 ≦ 取得した上限 - 1000[ms]) は終了の依頼と猶予の後に、収まらない場合と取得に失敗した場合は終了の依頼なしで直ちに、ジョブが強制終了され、その後に親が既存の手順で終了する (`SystemParametersInfoW` の mock) | - | ○ | ○ |
| AC-32 | 終了要求コールバックを登録していない親が終了要求を受けてから終了するまでの間に、中継の対象の同期の実行を新しく呼ぶと、子を起動せずに `CPLAT_ERR_CANCELED` が返り、保留が延びない。中継の対象でない同期の実行は、既存の動作のまま起動する | ○ | ○ | ○ |
| AC-33 | testfw に `SystemParametersInfoW` の mock があり、未注入時は実関数へ委譲する | - | ○ | ○ |
| AC-34 | 待機中の一覧への登録と終了要求の判定が不可分に行われ、終了要求を受けた直後に登録を始めた中継の対象の同期の実行が、子を起動せずに `CPLAT_ERR_CANCELED` を返す (注入による単体テスト) | ○ | ○ | ○ |

- AC-13、AC-29、AC-30 の Windows の確認は、テストがコンソールを持つ場合に限ります。CI のジョブがコンソールを持たない場合の扱いは、「未確認の事項」に記載します。
- 実プロセスを起動するテストは、ポートなどの共有の資源を使いません。孫の生存の確認には、PID とファイルの目印を使います。

## 未確認の事項

次の事項は、この文書の作成の時点で確かめていません。実装の際に確かめ、仕様と異なる結果になった場合は、対象成果物への書き込みを止めて確認します。

- **`systemctl stop` の最悪の待ち時間**: 停止の上限 (90 秒) を過ぎて `SIGKILL` を送った後に、`systemctl stop` がどこまで待つかは、公式の文書と実機で確かめていません。`stop` の期限 (200 秒) は、この待ちに余裕を見た値です。
- **Windows の最小の版の関係**: コンソールの UTF-8 の扱いは Windows 10 1903 以降、子孫の管理は Windows 10 と Windows Server 2016 以降が前提です。Windows Server のどの版が 1903 以降に当たるかは確かめていません。文書には機能ごとの前提として併記し、cplat 全体の最小の版を 1 つに定めることは行いません。
- **cplat がシグナルを扱う箇所の全体**: `signal(`、`sigaction(`、`SetConsoleCtrlHandler(`、`pthread_sigmask` を `prod/libsrc` で検索して見つけた箇所だけを確かめました。文書に載せる一覧は、実装の際に確定します。
- **バッチ ファイルの拒否する文字の十分性**: 拒否する文字の集合は、`cmd.exe` の文書と公開されている事例に基づいて定めたものです。許可した文字で引数がコマンドとして実行されないことは、AC-08 のテストで代表的な文字を確かめますが、網羅的な確認は行いません。
- **コンソールを持たない親からの終了の依頼**: Windows のサービスなどから `CTRL_BREAK_EVENT` を送った場合の動作は、実機で確かめていません。出典の記載に基づき、届かないものとして仕様を定めています。
- **CI の Windows のジョブがコンソールを持つか**: 持たない場合、AC-03、AC-13、AC-29、AC-30 の Windows の確認は、Windows 側のセッションでの局所テストだけになります。
- **`CreateProcessWithTokenW` の経路での孫の終了**: 実機確認は、孫を起動しない形で行いました。管理者権限が必要なため、単体テストは mock で確かめます (AC-16)。実プロセスでの確認は行いません。
- **Windows 11 以外の版での動作**: Windows 10 と Windows Server 2016 以降を前提としますが、実機確認は Windows 11 だけです。
- **`append_windows_quoted_arg()` の引用**: バックスラッシュの直後に二重引用符が続く引数の引用に、疑いがあります (残課題一覧の BL-001)。この案件では、バッチ ファイルの経路でこの関数を使いません。実行体の経路の確認と修正は、この案件の範囲に含めていません。
- **Linux の前提とする環境**: ディストリビューションとカーネルの最小の版は、いまの文書とコードに記載がありません。`prerequisites.md` の初版には書きません。
- **shutdownTest のテスト ファイルと、testfw の mock の既定の動作を定義するファイル**: ファイル名は、実装の際に特定します。
- **cplat を使うプロセスが、すでに `User32.dll` を読み込んでいること**: cplat は `Shell32.lib` をリンクしていますが、`Shell32.dll` が `User32.dll` に依存し、cplat を使うプロセスで `User32.dll` がすでに読み込まれていることは、この環境 (WSL) で確かめていません。実装の際に Windows 側で `dumpbin /dependents` などで確かめ、読み込まれていない場合 (`User32.lib` のリンクの追加で `CTRL_LOGOFF_EVENT` と `CTRL_SHUTDOWN_EVENT` を受け取らなくなる場合) は、対象成果物への書き込みを止めて確認します。
- **時間の上限があるイベントの実機での動作**: `CTRL_LOGOFF_EVENT` と `CTRL_SHUTDOWN_EVENT` は、ログオフとシャットダウンで発生するため、実機では確かめません。判定は mock で確かめます (AC-31)。
- **`serviceLinuxTest` の現在の `popen()` の扱い**: testfw に `popen` の mock はなく、テスト コードに `popen` の記載もありません。現在のテストが実際の `systemctl --version` を実行しているかは、確かめていません。
