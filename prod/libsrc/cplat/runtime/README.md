---
short-title: "runtime"
---

# runtime - 実行時補助ユーティリティ

`runtime` は、実行時にホストやモジュール、プロセスの情報を取得したり、外部ライブラリの関数を動的に解決したりするためのユーティリティ群です。  
公開ヘッダーは `cplat/runtime/` 配下に関心ごとに分割しています。

## 目的

共有ライブラリやプラグイン型の構成では、実行時に「自分がどこからロードされたか」「どの関数実装を外部ライブラリへ委譲するか」を知りたい場面があります。  
このモジュールは、そのための最低限の共通部品を提供します。

- 現在のホストの DNS ホスト名を UTF-8 で取得できます。
- 関数アドレスから所属モジュールのパスや basename を取得できます。
- 設定ファイルに基づいて関数シンボルを動的に解決できます。
- 解決結果をキャッシュし、同じ関数を繰り返し高速に呼べる
- Linux と Windows のローダー API 差異を吸収できます。

## 構成

### module_info

`module_info` は、指定した関数アドレスが属するモジュールの情報を取得する機能です。

- `cplat_module_get_path`: モジュールの絶対パスを取得します。
- `cplat_module_get_basename`: モジュールの basename を取得します。

典型的には、ロード中の共有ライブラリ自身の名前から設定ファイル名やログ識別子を組み立てる用途で使います。

### host

`host` は、現在のホストを識別する情報を取得する機能です。

- `cplat_host_get_name`: DNS ホスト名を UTF-8 で取得します。
- `CPLAT_HOST_NAME_SIZE`: ホスト名格納用の推奨配列サイズ (NUL 終端込み)

Linux では `gethostname`、Windows では `GetComputerNameExW(ComputerNameDnsHostname)` を使用します。  
返る値は OS が保持する DNS ホスト名であり、FQDN であることは保証しません。

### process_info

`process_info` は、現在のプロセスの実行ファイル本体の情報取得と、Linux/Windows での子プロセス起動を担う機能です。管理者権限確認や昇格起動の責務は持たず、コンソール コンポーネントにも依存しません。

- `cplat_process_get_executable_path`: プロセスの実行ファイル絶対パスを取得します。
- `cplat_process_start` / `cplat_process_wait` / `cplat_process_get_exit_status` / `cplat_process_get_child_pid` / `cplat_process_terminate` / `cplat_process_dispose`: 子プロセスの起動・時間幅を指定した待機・終了の値の取得・PID 取得・強制終了・破棄
- `cplat_process_run_sync`: 子プロセスを起動し、指定した時間幅で終了まで同期的に待機します。

終了の値 (`cplat_process_exit_status`) は、終わり方の種別、終了コード、異常終了の値の 3 つです。Linux では `waitpid()` の状態から決め、Windows では OS の終了の値から種別を推定します。

起動の関数は、起動できない場合に、結果コード、失敗した段階 (`cplat_process_start_stage`)、OS のエラーの詳細を返します。

プロセス待機の時間幅は、即時、有限、無期限を指定できます。期限付き待機は単調時計を使い、UTC 時刻の補正に影響されません。

`cplat_module_get_path()` は関数アドレスが属するモジュールを返すため、Windows では DLL を指す場合があります。`cplat_process_get_executable_path()` は常にプロセス本体 (`.exe`) のパスを返します。  
典型的には、サービス登録時の `ExecStart` や SCM の `binPath` 設定に使います。

### process_priority

`process_priority` は、プロセスの優先度を、Linux と Windows で同じ値で扱う機能です。

- `cplat_process_set_priority` / `cplat_process_get_priority`: 自プロセスの優先度を設定・取得します。
- 子プロセスの優先度は、`cplat_process_options` の `priority` に同じ値で指定します。

スレッドごとの指定や I/O の優先度などの細かい調整には、OS 別の `process_priority_linux` と `process_priority_windows` を使います。

### elevated_process

`elevated_process` は、管理者/root 権限の確認と、必要に応じた昇格プロセスの起動を担う機能です。プロセスの待機・終了の値の取得・破棄は `process_info` を再利用しますが、`process_info` 側が `elevated_process` に依存することはありません。

- `cplat_elevated_process_is_elevated`: 現在のプロセスが管理者/root 権限で動作しているかを確認します。
- `cplat_elevated_process_run_if_needed`: 管理者/root 権限が必要な処理のため、必要に応じて昇格実行します。
- `cplat_elevated_process_run_with_result`: 同様に昇格実行し、昇格プロセスが報告した結果メッセージを取得します。
- `cplat_elevated_process_extract_result_target` / `cplat_elevated_process_report_result`: 昇格プロセス側で結果メッセージを報告します。
- `cplat_elevated_process_run_piped`: 同様に昇格実行し、昇格プロセスの標準出力と標準エラー出力を名前付きパイプで受け取ります。
- `cplat_elevated_process_attach_output_pipes`: 昇格プロセス側で、標準出力と標準エラー出力を呼び出し元のパイプへ接続します。

`cplat_elevated_process_run_if_needed()` は、権限が必要な処理の入口で呼び出します。Windows では未昇格の場合に UAC を要求して現在の実行ファイルを再起動し、Linux では実効ユーザー ID が root でなければ失敗します。Windows で親にコンソールがある場合は、昇格プロセスのコマンド ラインへ親プロセス ID と親コンソールの window ハンドルを引き継ぎフラグとして付与します。昇格プロセス側は `cplat_console_attach_parent()` でこれを検出し、親コンソールへ確実に再接続したことを確認したうえで出力を元のコンソールへ戻します。

ただし、以前の実機調査では、UAC 昇格直後の親コンソール再割り当てにおいて、CRT のストリーム (`printf`、`fprintf`) を経由した書き込みが失敗する現象と、書き込みが `ERROR_INVALID_HANDLE` で間欠的に失敗する現象 (一度失敗すると再試行しても同じエラーで失敗) を確認していました。このうち `ERROR_INVALID_HANDLE` の原因は、`FreeConsole()` で閉じられた一時コンソールの標準ハンドルの値を CRT の fd 0〜2 が持ち続け、`AttachConsole()` 後の `CreateFileW()` が同じ値を再利用した結果、開き直しの `_close()` が新しいハンドルやコンソール接続のハンドルを 2 重に閉じていたことと特定されました。対策として、`cplat_console_attach_parent()` は `FreeConsole()` の前に fd 0〜2 を `NUL` へ付け替えて古いハンドルを 1 回だけ閉じます。`NUL` は古いハンドルを開いたまま別に開き、元の標準ハンドルの値と重ならないようにします。昇格したプロセスの `FreeConsole()` は開始時の標準ハンドルの値を何を指しているかに関係なく閉じるため (検証機での実測)、同じ値を再利用する `_dup2()` による付け替えでは防げなかったためです (詳細は `app/cplat/prod/libsrc/cplat/console/README.md` 参照)。修正後は、検証機 (Windows 11 24H2) での反復 300 回のすべてで表示に成功しました。ただし、ほかの版の Windows では確認していないため、確実に結果を表示したい場合は `cplat_elevated_process_run_with_result()` を使ってください。こちらは昇格プロセスのコンソールを一切引き継がず、結果メッセージを一時ファイル経由で受け渡します。昇格プロセス側は起動直後に `cplat_elevated_process_extract_result_target()` を呼び出し、処理結果を `cplat_elevated_process_report_result()` で報告します。呼び出し元プロセス (常に未昇格、かつ自分自身の正常なコンソールを保持している) が、そのメッセージを `printf`/`fprintf` で表示します。

昇格プロセスの出力を逐次、そのまま表示したい場合は `cplat_elevated_process_run_piped()` を使ってください。`ShellExecuteExW()` へ渡す `SHELLEXECUTEINFOW` には、ハンドルの継承を指定するメンバーがありません。そこで呼び出し元は、stdout 用と stderr 用の名前付きパイプを作成し、パイプの名前を決めるトークン文字列を内部フラグとして昇格プロセスへ渡します。昇格プロセス側は、起動直後に呼び出す `cplat_elevated_process_attach_output_pipes()` で、パイプを名前で書き込み用に開きます。整合性レベルが低い主体は、既定では、整合性レベルが高いオブジェクトへ書き込めませんが、パイプは未昇格の呼び出し元が作成するため、昇格プロセスからの書き込みはこの制限を受けません。そのうえで、Win32 の標準ハンドルと CRT の stdout / stderr を付け替えます。

パイプの名前は、呼び出し元のプロセス ID と乱数から作ります。同じ名前のパイプが先に存在する場合、呼び出し元は UAC を要求する前に失敗を返します。パイプには LocalSystem、Administrators、および呼び出し元のユーザーに対するアクセス許可を明示し、接続してきたクライアントのプロセス ID を起動したプロセス ID と照合します。昇格プロセスは、呼び出し元が昇格プロセスになりすませないよう、匿名の偽装レベルを指定してパイプを開きます。昇格プロセスがパイプを開けない場合、`cplat_elevated_process_attach_output_pipes()` は失敗を返します。昇格プロセスがパイプへ接続しないまま終了した場合、呼び出し元は `CPLAT_ERR_UNKNOWN` を返します。同じユーザーのまま昇格する場合と、別の管理者アカウントの資格情報を入力して昇格する場合の両方を、Windows 11 (24H2) で確認しています。

呼び出し元は昇格プロセスの終了を待つ間もパイプを読み続け、読み取った内容をコールバックへ渡します。コールバックに NULL を指定した場合は、自分の stdout / stderr へそのまま書き込みます。この方式では、昇格プロセスがコンソールへ一切書き込まないため、前述の `ERROR_INVALID_HANDLE` の影響を受けません。また、呼び出し元の出力がリダイレクトされている場合も、昇格プロセスの出力はそのリダイレクト先へ届きます。

```mermaid
sequenceDiagram
    autonumber off
    participant P as 呼び出し元 (未昇格)
    participant C as 昇格プロセス
    P->>P: CreateNamedPipeW (stdout 用、stderr 用) と ConnectNamedPipe の開始
    P->>C: runas + SW_HIDE + パイプのトークンを決めるフラグ
    C->>P: CreateFileW でパイプを書き込み用に開く
    P->>P: GetNamedPipeClientProcessId でクライアントの PID を照合
    C->>C: stdout / stderr を付け替え
    loop 昇格プロセスの終了まで
        C->>P: パイプへ出力
        P->>P: PeekNamedPipe / ReadFile で読み取り、コールバックへ渡す
    end
    P->>P: 残りを読み切り、終了コードを取得
```

Figure: 名前付きパイプによる昇格プロセスの出力の受け渡し

stdout と stderr は別のパイプで受け取るため、両者の間の出力順序は保証しません。昇格プロセスの標準入力は `NUL` デバイスへ付け替え、呼び出し元からは渡しません。未昇格のプロセスから、昇格プロセスを入力で操作できないようにするためです。

### abort

`abort` は、継続が危険な状態を検出してプロセスを異常終了させる機能です。

- `CPLAT_ASSERT`: 条件が偽の場合に、失敗位置を標準エラー出力へ書き出してプロセスを異常終了します。
- `CPLAT_ABORT`: 文字列リテラルで理由を指定し、発生位置を標準エラー出力へ書き出して無条件に異常終了します。
- `cplat_abort_register`: 異常終了の直前に呼び出すコールバックを登録します。
- `cplat_abort_at`: 種別、メッセージ、発生位置を指定して異常終了の処理を実行します。

`CPLAT_ASSERT` は標準の `assert` と異なり、`NDEBUG` の定義有無に関わらず常に条件を 1 回評価します。  
`cplat_abort_event` は message、file、function、line、kind の順に異常終了の情報を保持し、`cplat_abort_fn` 型のコールバックへ渡します。  
`cplat_abort_kind` は、条件が偽の場合の `CPLAT_ABORT_KIND_ASSERTION_FAILED` (1) と、無条件の異常終了の `CPLAT_ABORT_KIND_REQUESTED` (2) を区別します。  
コールバックは登録の逆順に呼び出し、すべて戻ったあとで `abort()` します。  
異常終了の処理中にロックを取らないよう、コールバックの一覧は先頭へ追加するだけの単方向リストとし、登録の解除は提供しません。

### sym_loader

`sym_loader` は、設定ファイルで指定したライブラリ名と関数名から、使えた移譲先の関数ポインターを書いた順に返す機構です。  
オーバーライド可能な関数や、実行環境によって差し替える関数の呼び出しに向いています。すべてを呼ぶか、添字 0 だけを呼ぶかは利用側が決めます。

- `CPLAT_SYM_LOADER_ENTRY_INIT`: キーだけを受け取る静的エントリ初期化
- `cplat_sym_loader_init`: 設定ファイル読み込み
- `cplat_sym_loader_count`: 使えた移譲先の件数
- `cplat_sym_loader_get`: 添字で関数アドレスを取得
- `cplat_sym_loader_is_default`: 明示的既定値か確認
- `cplat_sym_loader_is_failed`: 内部失敗が有効か確認。有効な失敗はこの関数では解消しません
- `cplat_sym_loader_reject_count` / `cplat_sym_loader_reject_get`: 除外した先と理由の取得
- `cplat_sym_loader_info`: 利用側の列の表示。内部失敗や解放待ちはエラーです
- `cplat_sym_loader_dispose`: 後始末。失敗したハンドルは後で再試行します

## 設計の要点

### module_info

`module_info` は、関数アドレスを手掛かりにして所属モジュールを特定します。

- Linux では `dladdr()` と `realpath()` を使用します。
- Windows では `GetModuleHandleEx()` と `GetModuleFileNameW()` を使用します。
- basename 取得時は拡張子を取り除きます。

そのため、設定ファイル名を `<basename>_extdef.jsonc` のように組み立てる用途と相性が良い構成です。

### sym_loader

`sym_loader` は、`func_key` ごとの解決情報を `cplat_sym_loader_entry` に保持します。  
初回解決時にライブラリ ロードとシンボル探索を行い、その結果をキャッシュします。

- Linux では `dlopen` / `dlsym` を使用します。
- Windows では `LoadLibraryU` / `GetProcAddress` を使用します。
- 解決処理は内部ロックで保護されます。
- 1 度解決した結果はエントリ内へ保持されます。
- 設定ファイルの JSONC 解析には cjson の拡張 API を利用します。

## sym_loader の利用手順

### エントリを静的定義する

```c
static cplat_sym_loader_entry sfo_sample_func = CPLAT_SYM_LOADER_ENTRY_INIT("sample_func");
```

### エントリ配列を用意する

```c
cplat_sym_loader_entry *const fobj_array[] = {
    &sfo_sample_func,
};
```

### ロード時に設定ファイルを読む

```c
int rc = cplat_sym_loader_init(fobj_array, fobj_count, configpath);
if (rc != CPLAT_OK && rc != CPLAT_SKIPPED) {
    /* 設定の読み込みまたは適用の失敗を処理する */
}
```

### 呼び出し時に型付きで解決する

```c
size_t count;
void *address;
if (cplat_sym_loader_count(&sfo_sample_func, &count) != CPLAT_OK) {
    return SAMPLE_ERR_UNKNOWN;
}
if (count == 0u) {
    *result = a + b;
    return 0;
}

if (cplat_sym_loader_get(&sfo_sample_func, 0u, &address) != CPLAT_OK) {
    return SAMPLE_ERR_UNKNOWN;
}
sample_func_t fp = (sample_func_t)address;
return fp(a, b, result);
```

### 明示的アンロード前に解放する

```c
if (cplat_sym_loader_dispose(fobj_array, fobj_count) != CPLAT_OK) {
    /* アンロードせずに解放を再試行する */
}
```

## 設定ファイル形式

`cplat_sym_loader_init` が読む設定ファイルは、`func_key` をキーにした JSONC object です。  
`//` 行コメント、C 形式のブロック コメント、末尾カンマを利用できます。

```jsonc
// sample_func を外部実装へ委譲する例
{
  "sample_func": {
    "lib": "sample_override",
    "func": "sample_func_impl",
  },
}
```

- ルートは JSONC object です。
- 各プロパティ名が `func_key` に対応します。
- 値は、移譲先 1 件の object、または書いた順の配列です。各要素は文字列フィールド `lib` と `func` を持ちます。
- `//` 行コメントおよび C 形式のブロック コメントを利用できます。
- オブジェクトと配列の末尾カンマを利用できます。
- オブジェクトでも配列でもない値、文字列でない `lib` または `func`、未知の `func_key` は採用せず、診断の列にも入れません。
- 設定された名前は、両 OS とも終端を除く 255 バイトまで解決できます。256 バイト以上は診断理由 -2 です。`CPLAT_SYM_LOADER_NAME_SIZE` は終端を含む 256 バイトのバッファー幅であり、設定名の上限ではありません。診断が返す名前は切り詰めません。
- 空の名前、長すぎる名前、モジュールを開けない名前、見つからないシンボル、片方だけが `default` の組は、その組だけを外します。使えた組は残ります。
- 同じキーが複数回あるときは、後の object または配列が前の組を置き換えます。捨てた組は診断理由 -7 です。後から来た数値などの値は置き換えません。
- ファイル未存在は `CPLAT_SKIPPED`、読取や解析の失敗はエラーを返し、エントリを変えません。
- 除外した項目だけでは `cplat_sym_loader_info` は失敗せず、内部失敗や解放待ちはエラーを返します。
- ロックやメモリの確保に失敗したときは、移譲先が無い成功と区別できる内部失敗として残り、次の件数、取得、診断、明示的既定値、情報表示でやり直します。

`lib` と `func` の両方が `default` で、そのキーの組が 1 件だけのときは、明示的既定値です。件数は 0 で、モジュールは開きません。2 件以上の中にその組があると、そのキーは全体を適用せず、保持した組はすべて診断理由 -5 です。片方だけが `default` の組は診断理由 -6 で、こちらより先に -5 を判定します。

## 使い方

### module_info

共有ライブラリ自身の basename を取得して、設定ファイル名を組み立てる例です。

```c
#include <cplat/runtime/module.h>

char basename[256] = {0};
if (cplat_module_get_basename(basename, sizeof(basename), (const void *)onLoad) == 0) {
    /* basename を使って設定パスを決める */
}
```

### sym_loader

関数を外部実装へ委譲できるようにする基本形です。

```c
#include <cplat/runtime/sym_loader.h>

typedef int (*sample_func_t)(int a, int b, int *result);

static cplat_sym_loader_entry sfo_sample_func = CPLAT_SYM_LOADER_ENTRY_INIT("sample_func");

int sample_func(int a, int b, int *result)
{
    size_t count;
    void *address;
    sample_func_t fp;

    if (cplat_sym_loader_count(&sfo_sample_func, &count) != CPLAT_OK) {
        return SAMPLE_ERR_UNKNOWN;
    }
    if (count == 0u) {
        *result = a + b;
        return 0;
    }

    if (cplat_sym_loader_get(&sfo_sample_func, 0u, &address) != CPLAT_OK) {
        return SAMPLE_ERR_UNKNOWN;
    }
    fp = (sample_func_t)address;
    return fp(a, b, result);
}
```

## プラットフォームごとの動作

### Windows

- `module_info` は Win32 API ベースで DLL パスを取得します。
- `process_info` は UAC を使った昇格再起動に対応します。
- `sym_loader` は `.dll` を内部で補完してロードします。
- ロックは `cplat_local_lock` を使用します。

### Linux / 非 Windows

- `module_info` は `dladdr()` ベースで `.so` の位置を特定します。
- `process_info` は root 権限の確認を行います。
- `sym_loader` は `.so` を内部で補完してロードします。
- ロックは `cplat_local_lock` を使用します。

## 注意点

- 初回の設定読み込みは constructor / `DllMain` から呼べます。Windows の `DllMain` 内では解決、再初期化、解放を行いません
- `cplat_sym_loader_dispose` は通常の呼び出しコンテキストで実行し、失敗時はアンロードせずに再試行します
- `init` と `dispose` の開始後は以前取得した関数ポインターと診断文字列を使いません。取得やポインターの利用との並行実行も禁止します
- `sym_loader` はライブラリ名に拡張子を含めず設定します
- 件数の取得に成功し、出力値が 0 のときは移譲先がありません。内部失敗は結果コードで区別し、`cplat_sym_loader_is_failed` の出力値は 1 です
- オーバーライド実装側から元の関数を再帰的に呼ぶ構成は避けてください

## 関連ヘッダー

- `cplat/runtime/abort.h`: 継続が危険な状態での異常終了
- `cplat/runtime/host.h`: ホスト識別情報取得
- `cplat/runtime/module.h`: モジュール情報取得
- `cplat/runtime/process.h`: プロセス情報取得
- `cplat/runtime/shutdown.h`: 終了コールバックの登録
- `cplat/runtime/sym_loader.h`: 動的シンボル解決

## 終了処理の構成

### shutdown

`shutdown` は、プロセスの終了やシグナル受信時にコールバックを実行する機能です。

- `cplat_shutdown_register`: 終了コールバックを登録します。
- `cplat_shutdown_request_register`: 終了要求コールバックを登録します。

終了コールバックは、正常な終了 (`atexit`)、シグナル受信 (Linux)、コンソール制御イベント (Windows) のいずれでも実行されます。  
終了要求コールバックは、シグナル受信 (Linux) またはコンソール制御イベント (Windows) を受けたときにだけ実行され、処理を引き受けた場合は終了コールバックを実行しません。

### 内部の後始末の段

cplat の内部モジュールは、正常な終了 (`atexit`) とライブラリのアンロード時にだけ動く「内部の後始末の段」で内部の資源を解放します。

- 利用者の終了コールバックの後に、登録の逆順で実行します。
- シグナルやコンソールを閉じる操作の経路では実行しません。シグナルの経路で利用者の終了コールバックを実行済みでも、正常な終了の時点でこの段は実行します。
- 後始末の処理は何度呼んでも安全であり、解放した後はポインターを NULL に戻します。

この仕組みは内部専用であり、公開 API は提供しません。
