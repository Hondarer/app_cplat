---
short-title: "console"
---

# console - Windows コンソール設定ヘルパー

`console` は、Windows と Linux の両方で同一の呼び出しコードを使用できるコンソール初期化ユーティリティです。

## 目的

Windows では、アプリケーション マニフェストの `activeCodePage=UTF-8` によりプロセスの ANSI コード ページ (ACP) を UTF-8 に設定でき、`argv`、CRT narrow API、Win32 `-A` API を UTF-8 を前提として扱えます。  
対応する版は [cplat の前提](https://github.com/Hondarer/app_cplat/blob/main/docs/prerequisites.md) に記載しています。

一方、接続先コンソールにはプロセス ACP とは別に入力コード ページと出力コード ページがあります。このモジュールは、Windows のコンソール設定をアプリケーションの UTF-8 前提に合わせ、ANSI エスケープ シーケンスによる色やカーソル制御を利用できるように設定します。

- コンソール入力コード ページを UTF-8 に設定
- コンソール出力コード ページを UTF-8 に設定
- stdout / stderr の Virtual Terminal Processing を有効化
- Linux では `cplat_console_init` / `cplat_console_dispose` は no-op

## 設計の要点

このモジュールは、CRT の `printf` / `fprintf` を置き換えません。stdout または stderr がコンソール (TTY) である場合にのみ、接続先コンソールの状態を確認し、必要な設定を行います。

- すでに UTF-8 のコード ページは変更しません。
- 変更前のコード ページとコンソール モードは保存し、通常終了時に復元します。
- stdout と stderr の両方をパイプやファイルへリダイレクトした場合は、初期化処理を行いません。
- stdout だけをリダイレクトした場合は、コンソールのままの stderr のためにコード ページを変更し、stderr の VT 処理を有効化します。
- `cplat_console_init` は stdin / stdout / stderr のハンドルを変更しません (昇格時の再接続は `cplat_console_attach_parent` が担当します)。

`activeCodePage=UTF-8` マニフェストはプロセス ACP を UTF-8 にする設定です。コンソールの入力コード ページ / 出力コード ページは別の状態であるため、このモジュールでは `SetConsoleCP(CP_UTF8)` / `SetConsoleOutputCP(CP_UTF8)` を引き続き使用します。

## 代表 API

### cplat_console_init

コンソール ヘルパーを初期化します。

- Windows ではコンソール入出力コード ページと VT 処理を設定します。
- Linux では何もしません。
- 二重呼び出し時は追加の初期化を行いません。
- stdout と stderr のいずれもコンソールでない場合は何もしません。

### cplat_console_dispose

コンソール ヘルパーを終了し、変更した状態を元に戻します。

- Windows では変更前のコンソール入出力コード ページとコンソール モードを復元します。
- Linux では何もしません。
- 未初期化時や複数回呼び出し時でも安全に動作します。
- 通常終了時は終了コールバック経由で自動的に呼ばれるため、明示的な呼び出しは不要です。

### cplat_console_attach_parent

昇格起動された場合に、親プロセスのコンソールへ再接続します。

- Windows では `cplat_elevated_process_run_if_needed` が UAC 昇格で自プロセスを再起動した際に付与する引き継ぎフラグを検出します。
- `AttachConsole` で親コンソールへ接続し、stdin / stdout / stderr を親コンソール (CONIN$ / CONOUT$) へ再割り当てします。
- 検出したフラグは `argv` から取り除き、`argc` を 1 減らします。
- Linux では何もせず `CPLAT_OK` を返し、`attached_out` が NULL でなければ 0 を格納します。
- プログラム開始直後、引数解析および `cplat_console_init` より前に呼び出します。

この関数は次の仕組みで昇格プロセスの出力を元のコンソールに表示します。UAC 昇格 (`ShellExecuteExW` の `runas` 動詞) に渡す `SHELLEXECUTEINFOW` には、ハンドルの継承を指定するメンバーがありません。また、整合性レベルが低いプロセスから高いプロセスへのアクセスは制限されます。そこで親プロセス ID と親コンソールの window ハンドルをコマンド ラインで渡し、昇格プロセス側が親コンソールへ接続し直します。親側は昇格プロセスの一時コンソールを隠して起動するため、別ウインドウは表示されません。

```mermaid
sequenceDiagram
    autonumber off
    participant P as 親プロセス (未昇格)
    participant C as 昇格プロセス
    P->>C: runas + SW_HIDE + 親 PID / 親 HWND フラグ
    C->>C: FreeConsole / AttachConsole(親 PID)
    C->>C: GetConsoleWindow() が親 HWND に一致するまで待機
    C->>C: CONOUT$ / CONIN$ を std へ再接続
    C-->>P: 同一コンソールへ出力
```

Figure: 昇格時のコンソール引き継ぎ

昇格直後は、子プロセスの一時コンソール (conhost) の割り当てが非同期に進みます。子プロセスが独自の一時コンソールへ接続されたままの瞬間に `AttachConsole` を呼び出すと `ERROR_ACCESS_DENIED` で失敗します (`AttachConsole` は呼び出し元がすでにコンソールへ接続済みである場合に失敗します)。この失敗時は標準ハンドルの付け替えを行わず、かつ直前に `FreeConsole` 済みであるため、子プロセスはどのコンソールにも接続されず出力先を喪失します。これを防ぐため、`FreeConsole` と `AttachConsole` を有界リトライし、割り当てが安定するまで数回試行します。通常は 1 回目または 2 回目で接続できます。

- 親コンソール接続: `FreeConsole()` と `AttachConsole()` を有界リトライし、親コンソールへ一度でも接続できるまで待機します。
- 親コンソール確認: 接続成功後、親 HWND が渡されている場合は `GetConsoleWindow()` が親 HWND に一致するまで有界リトライします。この段階では `FreeConsole()` を再度呼ばず、接続済みの親コンソールを保持します。全試行で一致しない場合でも、`AttachConsole()` 自体が成功していれば従来動作を下限として付け替えを続行します。
- 終了時ドレイン: 親コンソールへ再接続していた場合、終了時のフラッシュ後にコンソールへの同期 API (`GetConsoleScreenBufferInfo`) を 1 度呼び、直前の書き込みが conhost に処理されてからプロセスが終了するようにします。

これらのリトライはいずれも有界であり、確認に失敗してもコンソールへ接続されていれば従来動作を下限として付け替えを続行します。

### 再接続後の書き込み失敗の原因と対策

以前の実機調査では、`AttachConsole` の成功と親 HWND の一致を確認した後でも、再接続後の書き込みについて次の 2 つの現象を確認していました。

- CRT のストリーム (`printf`、`fprintf`) を経由した書き込みが失敗する。`cplat_console_write()` は CRT のストリームを経由しないため、この現象の影響を受けません。
- 書き込みが `ERROR_INVALID_HANDLE` で間欠的に失敗し、一度失敗すると再試行しても同じエラーで失敗する。`printf` / `fprintf` (FILE\* 経由) だけでなく `cplat_console_write()` でも発生していました。

その後の検証機での反復調査 (3 種の出力先 × 100 回で 67〜80 回失敗) により、`ERROR_INVALID_HANDLE` の間欠的な失敗の原因はハンドルの 2 重クローズであると特定されました。

1. `FreeConsole()` が一時コンソールの標準ハンドル (例: `0x6C`、`0x70`、`0x74`) を閉じる一方、CRT の fd 0〜2 は閉じ済みの値を持ったまま残ります。
2. `AttachConsole()` 後の `CreateFileW()` が同じハンドル値を再び割り当てます。
3. `reopen_crt_std_fd()` の `_close()` が古い値の名前で新しいハンドル (または `AttachConsole()` が作成したコンソール接続のハンドル) を閉じます。診断ログには `_open_osfhandle failed errno=9`、`unexpected fd`、`GetConsoleWindow()=0` が残り、以後の書き込みは `ERROR_INVALID_HANDLE` で失敗します。値の衝突がない回は成功していました。

対策として、`cplat_console_attach_parent()` は再試行ループで `FreeConsole()` を最初に呼ぶ前に 1 回だけ、CRT の fd 0〜2 を `NUL` デバイスへ付け替えます。

最初の修正では、`NUL` を 1 個開き、`_dup2()` で fd 0〜2 へ複製しました。しかし、検証機の反復 (3 種 × 100 回) の失敗は 70 回、72 回、67 回で、改善しませんでした。検証機での実測により、次の原因が分かりました。

- 昇格したプロセスの `FreeConsole()` は、プロセスの開始時の標準ハンドルの値 (`0x6C`、`0x70`、`0x74`) を、その時点で何を指しているかに関係なく閉じます。昇格していないプロセスでは起きませんでした。
- `_dup2()` は古いハンドルを閉じた直後に複製を作るため、`NUL` の複製が同じ値を再利用します。その複製を `FreeConsole()` が閉じ、同じ 2 重クローズが残ります。cplat を使わない確認用プログラムでは、8 回とも `NUL` のハンドルのうち 2 個が閉じられていました。

現在の方式では、古いハンドルを開いたまま `CreateFileW()` で `NUL` を fd ごとに 1 個ずつ (計 3 個) 開き、元の値と重ならない値を確保します。そのうえで、fd ごとに `_close()` で古いハンドルを閉じ、`_open_osfhandle()` で同じ番号へ `NUL` を割り当て、`SetStdHandle()` で Win32 の標準ハンドルも揃えます。付け替え前の `stdout` / `stderr` のバッファーは `fflush()` で送り出します。これにより、`FreeConsole()` が元の値を閉じても `NUL` のハンドルは影響を受けず、`AttachConsole()` 後の `reopen_crt_std_fd()` の `_close()` は自前で開いた `NUL` のハンドルだけを閉じます。確認用プログラムでは、この方式で 10 回とも `NUL` のハンドルは閉じられませんでした。

`FreeConsole()` の [Microsoft Learn の説明](https://learn.microsoft.com/en-us/windows/console/freeconsole) には、標準ハンドルを閉じる挙動の記載がありません。上記の挙動は検証機 (Windows 11 24H2) での実測です。

この方式を組み込んだ cplat では、検証機 (Windows 11 24H2) での反復 (3 種 × 100 回) の失敗が 0 回になり、300 回のすべてで `printf` と `cplat_console_write()` の標準出力への書き込みが表示されました。ただし、ほかの版の Windows では確認していません。UAC 昇格後に確実に結果を表示したい場合は、`cplat_console_attach_parent()` によるコンソール再接続ではなく、`cplat_elevated_process_run_piped()` または `cplat_elevated_process_run_with_result()` (`app/cplat/prod/libsrc/cplat/runtime/README.md` 参照) を使用してください。どちらも昇格プロセスのコンソールに一切アクセスしません。前者は昇格プロセスの標準出力と標準エラー出力を名前付きパイプで、後者は結果メッセージを一時ファイル経由で、呼び出し元プロセス (常に未昇格で、自分自身の正常なコンソールを保持している) へ渡すため、コンソール再接続の不具合の影響を受けません。

再現調査時は、環境変数 `CPLAT_CONSOLE_ATTACH_DIAG=1` を設定すると `%TEMP%/cplat_console_attach.log` へ再接続の診断ログを追記できます。  
このログには `detach_crt_std_fd_to_nul` (失敗時の `CreateFileW` / `fflush` / `_open_osfhandle` / fd の番号の不一致 / `SetStdHandle`) / `FreeConsole` (戻り値と直後の `GetLastError()`) / `AttachConsole` / `GetConsoleWindow` / `CONOUT$` オープン / `SetStdHandle` / 再接続直後の `GetStdHandle` 読み戻しとの一致 / `reopen` / 終了時ドレイン (`GetStdHandle` と `GetConsoleScreenBufferInfo` の戻り値および失敗時の `GetLastError()`)、および `cplat_console_write()` における `GetStdHandle`・`WriteConsoleU`・`WriteFile` の結果と失敗時の `GetLastError()` を記録します。  
ログの `WriteConsoleU` と `WriteFile` の行から、どちらの呼び出しが `ERROR_INVALID_HANDLE` で失敗したかを区別できます。

### cplat_console_write

`printf` / `fprintf` (FILE\* 経由) を使わず、`stdout` / `stderr` へ文字列を直接書き込みます。

- Windows では `GetStdHandle` で取得した Win32 ハンドルへ `WriteConsoleU` を呼び、失敗時に `WriteFile` へ切り替えて直接書き込む
- Linux では対象の fd へ `write()` で直接書き込む
- `printf` / `fprintf` (FILE\* 経由) は再接続後に書き込みを拒否することがあるため、`cplat_console_attach_parent()` が `attached_out` に 1 を格納した場合の出力は、本関数を使用すること

## 使い方

呼び出し側は OS ごとの `#ifdef` を記述せずに、同一のコードで利用できます。

```c
#include <cplat/console/console.h>
#include <stdio.h>

int main(void)
{
    char buf[256];

    cplat_console_init();

    printf("こんにちは\n");
    fprintf(stderr, "警告\n");

    if (fgets(buf, sizeof(buf), stdin) != NULL) {
        printf("input: %s", buf);
    }

    return 0;
}
```

`cplat_console_dispose()` は明示的に呼び出しても構いませんが、通常は必須ではありません。

## プラットフォームごとの動作

### Windows

- stdout または stderr がコンソールである場合にのみ初期化します。
- `SetConsoleCP(CP_UTF8)` / `SetConsoleOutputCP(CP_UTF8)` でコンソール入出力コード ページを UTF-8 にします。
- stdout / stderr のうちコンソールであるものの `ENABLE_VIRTUAL_TERMINAL_PROCESSING` を有効化します。
- 変更前の状態を通常終了時に復元します。

### Linux / 非 Windows

- `cplat_console_init` / `cplat_console_dispose` / 内部解放処理はいずれも no-op
- 呼び出し側は分岐不要

## 注意点

- Windows では `activeCodePage=UTF-8` マニフェストを併用してください。
- コード ページは接続先コンソール全体で共有する設定です。stdout だけをリダイレクトして実行した場合 (`cmd > out.txt` など) もコード ページを UTF-8 へ変更するため、同じコンソールを共有する子プロセスの出力も UTF-8 のコード ページに従います。これは cplat を利用するモジュールの制約です。
- `cplat_console_init` は stdout / stderr のハンドルを変更しません (昇格時の再接続は `cplat_console_attach_parent` を使用してください)。
- `cplat_console_attach_parent()` が `attached_out` に 1 を格納した場合、その後の `stdout` / `stderr` への出力は `printf` / `fprintf` ではなく `cplat_console_write()` を使用してください。
- UAC 昇格後に確実に結果を表示したい場合は、`cplat_console_attach_parent()` ではなく `cplat_elevated_process_run_piped()` または `cplat_elevated_process_run_with_result()` の使用を検討してください (前述の再接続後の書き込み失敗の原因と対策)。
- 対応する Windows の版は [cplat の前提](https://github.com/Hondarer/app_cplat/blob/main/docs/prerequisites.md) に記載しています。

## 参考リンク

- Microsoft Learn: Use UTF-8 code pages in Windows apps  
  https://learn.microsoft.com/en-us/windows/apps/design/globalizing/use-utf8-code-page  
  確認日: 2026-06-01。
- Microsoft Learn: Console Code Pages  
  https://learn.microsoft.com/en-us/windows/console/console-code-pages  
  確認日: 2026-06-01。
- Microsoft Learn: SetConsoleOutputCP function  
  https://learn.microsoft.com/en-us/windows/console/setconsoleoutputcp  
  確認日: 2026-06-01。
