# Windows のサービスの実機検証手順

この手順書は、`cplat` のサービス基盤 (`cplat/service/service.h`) のウォッチドッグを、Windows の実機で確かめる手順をまとめます。  
単体テストでは OS の関数を mock に置き換えるため、プロセスの異常終了、SCM による再起動、休止状態からの復帰は実機でしか確かめられません。  
各項目 (W1 から W5) は、操作するコマンドと期待する表示を示します。手順どおりに操作すれば、合否を判定できます。

## 目的

Table: 検証項目と確かめること

| 項目 | 確かめること |
|---|---|
| W1 | `on_run` が止まるサービスが、期限の後に異常終了し、SCM に再起動される。cplat の ERROR と、システムのイベント ログの記録が残る |
| W2 | 期限を無効にして登録すると、レジストリに値がなく、`on_run` が止まっても終了されない |
| W3 | 登録を解除すると、`Parameters` を含むサービスのキーが消える |
| W4 | 正常なサービスが、期限より長い休止状態 (S4) から復帰しても終了されない。`on_event` のあるサービスと、ないサービスで行う |
| W5 | 休止状態から復帰した後に `on_run` が止まると、期限切れで再起動される |

モダン スタンバイでの動作は、この手順書では扱いません。

## 必要な環境

- OS の版は [cplat の前提](prerequisites.md) に従います。
- Visual Studio または Build Tools の MSVC (`cl`)。手順では、x64 の開発者向け PowerShell (Developer PowerShell for VS) を、管理者として実行します。
- 検証の対象とする `libcplat` を、リポジトリ ルートで `make -C app/cplat` によりビルドしてあること。
- W4 と W5 では、休止状態 (`powercfg /a` の一覧にある「休止状態」) を使える機器。仮想マシンの場合は、復帰の操作 (仮想マシンの起動) ができること。Hyper-V では、動的メモリを無効にします。

検証は、実験用の PC または仮想マシンで行うことを勧めます。サービスを登録し、休止させるためです。

確認には実時間の待ちを含みます。W1 と W2 で各約 1 分、W4 で約 2 分、W5 で約 1 分です。

## 準備

### 作業ディレクトリ

```powershell
$Repo = 'C:\work\c-modernization-kit'    # リポジトリのルート
$Work = 'C:\cplatsvcverify'
New-Item -ItemType Directory -Path $Work | Out-Null
```

以降の手順は、同じ PowerShell で、この 2 つの変数を設定したまま実行します。

### 確認用プログラムのビルド

確認用プログラム `svcverify` は、この手順書の付録のソースをそのままファイルに保存して、作業ディレクトリでビルドして使います。リポジトリには加えません。  
`svcverify` は、実行ファイルの名前で条件を選びます。

Table: `svcverify` の条件と実行ファイルの名前

| 条件 | 実行ファイル | サービス名 | 定義 |
|---|---|---|---|
| 正常 | `svcverify-normal.exe` | `cplat-verify-normal` | `on_run` が 1 秒ごとに `cplat_service_wait_for_stop()` を呼ぶ。`on_event` を持つ |
| `on_event` なし | `svcverify-noevent.exe` | `cplat-verify-noevent` | 正常の定義から `on_event` を除く |
| `on_run` が止まる | `svcverify-stall.exe` | `cplat-verify-stall` | `on_run` が `cplat_service_wait_for_stop()` を呼ばずに、1 秒ごとに停止の要求を確かめて待ち続ける |
| 期限が無効 | `svcverify-nowatchdog.exe` | `cplat-verify-nowatchdog` | `on_run` が止まる定義を、期限を無効にして登録する |

すべての条件で `on_reload` を持ちます。`on_reload` が呼ばれると、`on_run` は `cplat_service_wait_for_stop()` を呼ばなくなります。W5 で使います。  
サービスとして動く場合のコールバックの記録と、サービス基盤のトレースは、作業ディレクトリの `log\svcverify-<条件>.log` に出します。

付録のソースを `C:\cplatsvcverify\svcverify.c` に UTF-8 で保存し、次のとおりビルドします。

```powershell
cd $Work
cl /nologo /utf-8 /W3 "/I$Repo\app\cplat\prod\include" svcverify.c /link "/LIBPATH:$Repo\app\cplat\prod\lib" libcplat.lib
copy "$Repo\app\cplat\prod\lib\libcplat.dll" $Work
copy "$Repo\app\cjson\prod\lib\libcjson_app.dll" $Work
copy "$Repo\app\zlib\prod\lib\libzlib_app.dll" $Work
copy "$Repo\app\openssl\prod\lib\libcrypto-3-x64_app.dll" $Work
copy "$Repo\app\openssl\prod\lib\libssl-3-x64_app.dll" $Work
foreach ($c in 'normal', 'noevent', 'stall', 'nowatchdog') { copy svcverify.exe "svcverify-$c.exe" }
.\svcverify-normal.exe
```

最後のコマンドが `usage: svcverify-<normal|noevent|stall|nowatchdog> <install|uninstall|run>` を表示すれば成功です。

### 確認用の関数

```powershell
function Show-Service([string]$Name) {
    $s = Get-CimInstance Win32_Service -Filter "Name='$Name'"
    '{0:HH:mm:ss} {1} state={2} pid={3}' -f (Get-Date), $Name, $s.State, $s.ProcessId
}
function Watch-Service([string]$Name, [int]$Seconds) {
    $previous = ''
    foreach ($i in 1..$Seconds) {
        $line = Show-Service $Name
        $current = $line.Substring(9)
        if ($current -ne $previous) { $line; $previous = $current }
        Start-Sleep -Seconds 1
    }
    Show-Service $Name
}
$Key = 'HKLM\SYSTEM\CurrentControlSet\Services'
```

`Watch-Service` は、状態またはプロセス ID が変わったときと、最後に、1 行を表示します。

## 項目ごとの手順と期待する結果

表示のプロセス ID と時刻は、実機の値に読み替えて比較します。  
合否は、各項目の「合否の判定」の条件を、すべて満たした場合に合格とします。

### W1 on_run が止まるサービスの異常終了と再起動

1. 登録し、保存された期限を確かめます。

    ```powershell
    $since = Get-Date
    .\svcverify-stall.exe install
    reg query "$Key\cplat-verify-stall\Parameters"
    ```

2. 起動し、60 秒の間、状態とプロセス ID の変化を記録します。

    ```powershell
    sc.exe start cplat-verify-stall
    Watch-Service cplat-verify-stall 60
    ```

3. cplat の記録と、システムのイベント ログの記録を確かめます。

    ```powershell
    Get-Content .\log\svcverify-stall.log -Encoding utf8
    Get-WinEvent -FilterHashtable @{ LogName = 'System'; Id = 7031; StartTime = $since } | Format-List TimeCreated, Message
    ```

合否の判定は、次のとおりです。

- 手順 1 の表示に、`CplatWatchdogTimeoutMilliseconds    REG_DWORD    0x7530` (30000) がある。
- 起動から 30 秒から 38 秒ほどでプロセスが終了し、終了の約 5 秒後に、異なるプロセス ID で再び `Running` になる。
- cplat の記録に、`on_run が cplat_service_wait_for_stop() を呼んでいません。` の WARNING と、`on_run の進行がウォッチドッグの期限 (30000 [ms]) までなかったため、プロセスを異常終了します。` の ERROR が、この順に 1 つのプロセスで 1 回ずつある。
- イベント ID 7031 の記録に、`cplat-verify-stall` が予期せず終了したことと、再起動の動作が示される。

Windows エラー報告の処理により、終了から再起動までの時間が延びる場合があります。測った値を記録します。

続けて、W3 を行います。

### W2 期限を無効にしたサービス

1. 登録し、レジストリに期限がないことを確かめます。

    ```powershell
    .\svcverify-nowatchdog.exe install
    reg query "$Key\cplat-verify-nowatchdog\Parameters" /v CplatWatchdogTimeoutMilliseconds
    ```

2. 起動し、60 秒の間、終了されないことを確かめます。

    ```powershell
    sc.exe start cplat-verify-nowatchdog
    Watch-Service cplat-verify-nowatchdog 60
    ```

3. 停止して、登録を解除します。

    ```powershell
    .\svcverify-nowatchdog.exe uninstall
    ```

合否の判定は、次のとおりです。

- 手順 1 の `reg query` が、キーまたは値が見つからないことを示すエラーになる。
- 手順 2 で、`Running` になった後、状態とプロセス ID が変わらない。

### W3 登録の解除とレジストリ キー

W1 で登録したサービスの登録を解除し、サービスのキーが消えることを確かめます。

```powershell
reg query "$Key\cplat-verify-stall" /s
.\svcverify-stall.exe uninstall
reg query "$Key\cplat-verify-stall"
reg query "$Key\cplat-verify-stall\Parameters"
```

合否の判定は、最初の `reg query` が `Parameters` を含むキーを表示し、登録の解除の後の 2 つの `reg query` が、キーが見つからないことを示すエラーになることです。  
サービスの管理画面 (`services.msc`) などがサービスを開いている間は、キーが残ります。閉じてから確かめてください。

### W4 休止状態からの復帰

> [!WARNING]
> この手順は OS を休止状態にします。ほかの作業に使っている機器では実施しないでください。リモートの接続は切れます。

1. 休止状態を有効にし、使えることを確かめます。もとの設定を戻せるように、変更の前の `powercfg /a` の表示も記録します。

    ```powershell
    powercfg /a
    powercfg /hibernate on
    powercfg /a
    ```

2. `on_event` のあるサービスと、ないサービスを登録して起動します。

    ```powershell
    $since = Get-Date
    foreach ($c in 'normal', 'noevent') {
        & ".\svcverify-$c.exe" install
        sc.exe start "cplat-verify-$c" | Out-Null
    }
    Start-Sleep -Seconds 5
    'normal', 'noevent' | ForEach-Object { Show-Service "cplat-verify-$_" } | Tee-Object "$Work\w4-before.txt"
    ```

3. 休止状態にします。40 秒より長く待ってから、機器または仮想マシンを起動して復帰させます。

    ```powershell
    Get-Date; shutdown.exe /h
    ```

4. 復帰の後、同じ PowerShell で 40 秒待ってから、状態と休止の長さを確かめます。

    ```powershell
    Start-Sleep -Seconds 40
    Get-Content "$Work\w4-before.txt"
    'normal', 'noevent' | ForEach-Object { Show-Service "cplat-verify-$_" }
    Get-WinEvent -FilterHashtable @{ LogName = 'System'; ProviderName = 'Microsoft-Windows-Power-Troubleshooter'; Id = 1; StartTime = $since } | Format-List TimeCreated, Message
    Get-Content .\log\svcverify-normal.log, .\log\svcverify-noevent.log -Encoding utf8
    ```

合否の判定は、次のとおりです。

- Power-Troubleshooter の記録または手元の時計で、休止が 40 秒より長い。
- 2 つのサービスの両方が `Running` で、プロセス ID が休止の前から変わらない。
- cplat の記録に、期限切れの ERROR がない。
- `normal` の記録に、休止の開始 (`on_event type=1`) と復帰 (`on_event type=2`) がある。復帰の通知は、2 回届くことがある。

復帰に失敗して OS が起動し直した場合は、サービスの不具合と区別して記録し、復帰できた回で判定します。

### W5 復帰した後のウォッチドッグ

W4 に続けて、同じサービスで行います。`on_reload` を呼び出し、`on_run` を止めます。

```powershell
foreach ($c in 'normal', 'noevent') {
    Get-Date -Format 'HH:mm:ss'
    sc.exe control "cplat-verify-$c" paramchange | Out-Null
    Watch-Service "cplat-verify-$c" 60
}
Get-Content .\log\svcverify-normal.log, .\log\svcverify-noevent.log -Encoding utf8
foreach ($c in 'normal', 'noevent') { & ".\svcverify-$c.exe" uninstall }
```

合否の判定は、2 つのサービスの両方で、次のすべてを満たすことです。

- `on_reload` の呼び出しから 30 秒から 38 秒ほどでプロセスが終了し、終了の約 5 秒後に、異なるプロセス ID で再び `Running` になる。
- cplat の記録に、期限切れの ERROR が 1 回ある。

## 後始末

```powershell
# 登録が残っている場合だけ、該当するサービスの登録を解除する
Get-Service 'cplat-verify-*'
foreach ($c in 'normal', 'noevent', 'stall', 'nowatchdog') {
    if (Get-Service "cplat-verify-$c" -ErrorAction SilentlyContinue) { & ".\svcverify-$c.exe" uninstall }
}

# 休止状態を、W4 の前に無効だった場合だけ、無効に戻す
powercfg /hibernate off

# 作業ディレクトリの削除
cd C:\
Remove-Item -Recurse -Force $Work
```

`Get-Service 'cplat-verify-*'` が何も表示せず、`Test-Path $Work` が `False` を表示すれば完了です。  
Windows エラー報告が保存した `svcverify` の記録は、`C:\ProgramData\Microsoft\Windows\WER` の下に残る場合があります。不要な場合は、`svcverify` の名前を含むものだけを削除します。

## 結果の記録

実施した項目は、次の形で記録します。不合格の項目は、観察した値、原因、扱いを加えます。

Table: 確認の結果

| 項目 | 環境 | 合否 | 観察した値 |
|---|---|---|---|
| W1 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン) | 合格 | 登録で `CplatWatchdogTimeoutMilliseconds` に `0x7530` を保存。起動から 15.0 秒で WARNING、37.5 秒で期限切れの ERROR を、この順に 1 回ずつ記録し、直後に例外 `0xc0000602` で異常終了。Windows エラー報告の処理で、SCM が終了を検出したのは約 3 秒後。検出から約 5 秒後に、異なるプロセス ID で再起動。システム ログにイベント ID 7031 (`Restart the service`) を記録 |
| W2 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン) | 合格 | 登録の後、期限の値はレジストリにない。`on_run` が止まったまま、起動から 73 秒後も `Running` でプロセス ID 不変。cplat の記録に WARNING と ERROR はなく、停止の要求で正常に終了 |
| W3 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン) | 合格 | 登録の解除の前は、サービスのキーに `Parameters` と期限の値がある。解除の後は、サービスのキーと `Parameters` のどちらも見つからない |
| W4 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン) | 合格 | 22:56:42 に休止状態へ移り、VM の起動により 22:58:21 に復帰 (Power-Troubleshooter の記録で約 99 秒)。起動の種別は休止状態からの復帰 (`The boot type was 0x2`) で、OS の起動時刻は休止の前と同じ。復帰から約 54 秒の時点で、`normal` と `noevent` の両方が `Running`、プロセス ID 不変。cplat の記録に WARNING と ERROR はない。`normal` は休止の開始の通知を 1 回、復帰の通知を 2 回受けた。モダン スタンバイは確認していない |
| W5 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン) | 合格 | `on_reload` の呼び出しから、`normal` は 36.7 秒、`noevent` は 36.0 秒で期限切れの ERROR を 1 回ずつ記録し、異常終了。SCM は、Windows エラー報告の処理の後、約 2 秒後に終了を検出し (イベント ID 7031)、その約 5 秒後に、異なるプロセス ID で再起動した |

## 付録 確認用プログラムのソース

次のソースを `svcverify.c` として保存します。

```c
/*
 * svcverify.c: cplat のサービス基盤のウォッチドッグを Windows で確認するためのサービス。
 * 実行ファイルの名前 (svcverify-<条件>.exe) で条件を選び、install、uninstall、run を実行する。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/service/service.h>
#include <cplat/sync/atomic.h>
#include <cplat/sync/sync.h>
#include <cplat/trace/tracer.h>

typedef struct condition
{
    const char *program;
    const char *service;
    int has_event;
    int stalls;
    int disables_watchdog;
} condition;

static const condition s_conditions[] = {{"svcverify-normal", "cplat-verify-normal", 1, 0, 0},
                                         {"svcverify-noevent", "cplat-verify-noevent", 0, 0, 0},
                                         {"svcverify-stall", "cplat-verify-stall", 1, 1, 0},
                                         {"svcverify-nowatchdog", "cplat-verify-nowatchdog", 1, 1, 1}};

static const condition *select_condition(const char *argv0);
static int run_command(const char *command, const condition *cond, cplat_service_definition *def);
static int on_start(void *user_data);
static int on_run(void *user_data);
static int on_stop(void *user_data);
static void on_event(const cplat_service_event_info *info, void *user_data);
static void on_reload(void *user_data);

static cplat_tracer *s_tracer = NULL;
static cplat_atomic_i32 s_stalled = CPLAT_ATOMIC_INIT(0);

int main(int argc, char *argv[])
{
    cplat_service_definition def;
    const condition *cond = (argc == 2) ? select_condition(argv[0]) : NULL;
    int rc;

    if (cond == NULL)
    {
        (void)fprintf(stderr, "usage: svcverify-<normal|noevent|stall|nowatchdog> <install|uninstall|run>\n");
        return EXIT_FAILURE;
    }

    if ((strcmp(argv[1], "run") == 0) && (cplat_service_prepare_run() != CPLAT_OK))
    {
        return EXIT_FAILURE;
    }

    s_tracer = cplat_tracer_create(CPLAT_TRACER_CONCURRENCY_TRACER_MANAGED);
    if (s_tracer == NULL)
    {
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "run") == 0)
    {
        /* サービスには標準エラー出力がないため、実行ファイルのディレクトリの log 配下へ出力する。 */
        (void)cplat_tracer_set_file_level(s_tracer, NULL, CPLAT_TRACE_LEVEL_VERBOSE, 0, 0, 0);
    }
    else
    {
        (void)cplat_tracer_set_stderr_level(s_tracer, CPLAT_TRACE_LEVEL_VERBOSE);
    }

    if (cplat_tracer_start(s_tracer) != CPLAT_OK)
    {
        cplat_tracer_dispose(&s_tracer);
        return EXIT_FAILURE;
    }

    cplat_atomic_store_i32(&s_stalled, cond->stalls, CPLAT_MEMORY_ORDER_SEQ_CST);

    memset(&def, 0, sizeof(def));
    def.name = cond->service;
    def.display_name = cond->service;
    def.description = "cplat service live verification";
    def.on_start = on_start;
    def.on_run = on_run;
    def.on_stop = on_stop;
    def.on_event = (cond->has_event != 0) ? on_event : NULL;
    def.on_reload = on_reload;
    def.tracer = s_tracer;

    rc = run_command(argv[1], cond, &def);

    (void)cplat_tracer_stop(s_tracer);
    cplat_tracer_dispose(&s_tracer);

    return rc;
}

static const condition *select_condition(const char *argv0)
{
    const char *base = argv0;
    const char *cursor;
    size_t length;
    size_t index;

    for (cursor = argv0; *cursor != '\0'; cursor++)
    {
        if ((*cursor == '\\') || (*cursor == '/'))
        {
            base = cursor + 1;
        }
    }

    for (index = 0; index < (sizeof(s_conditions) / sizeof(s_conditions[0])); index++)
    {
        length = strlen(s_conditions[index].program);
        if ((strncmp(base, s_conditions[index].program, length) == 0) &&
            ((base[length] == '\0') || (base[length] == '.')))
        {
            return &s_conditions[index];
        }
    }

    return NULL;
}

static int run_command(const char *command, const condition *cond, cplat_service_definition *def)
{
    cplat_service_install_options options;
    int exit_code = EXIT_FAILURE;
    int result;

    if (strcmp(command, "install") == 0)
    {
        memset(&options, 0, sizeof(options));
        if (cond->disables_watchdog != 0)
        {
            options.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED;
        }

        result = cplat_service_install(def, &options);
        (void)printf("install %s: result=%d\n", def->name, result);
        return (result == CPLAT_OK) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(command, "uninstall") == 0)
    {
        result = cplat_service_uninstall(def);
        (void)printf("uninstall %s: result=%d\n", def->name, result);
        return (result == CPLAT_OK) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(command, "run") == 0)
    {
        result = cplat_service_run(def, &exit_code);
        return (result == CPLAT_OK) ? exit_code : EXIT_FAILURE;
    }

    (void)fprintf(stderr, "unknown command '%s'\n", command);

    return EXIT_FAILURE;
}

static int on_start(void *user_data)
{
    (void)user_data;

    (void)cplat_tracer_write(s_tracer, CPLAT_TRACE_LEVEL_INFO, NULL, "svcverify: on_start");

    return 0;
}

static int on_run(void *user_data)
{
    cplat_timespan interval;

    (void)user_data;

    if (cplat_timespan_from_seconds(1, &interval) != CPLAT_OK)
    {
        return EXIT_FAILURE;
    }

    while (cplat_service_stop_requested() == 0)
    {
        if (cplat_atomic_load_i32(&s_stalled, CPLAT_MEMORY_ORDER_SEQ_CST) != 0)
        {
            /* 進行として数えない待機だけを続け、on_run が止まった状態を作る。 */
            (void)cplat_sleep(interval);
        }
        else
        {
            (void)cplat_service_wait_for_stop(interval);
        }
    }

    (void)cplat_tracer_write(s_tracer, CPLAT_TRACE_LEVEL_INFO, NULL, "svcverify: on_run returns");

    return 0;
}

static int on_stop(void *user_data)
{
    (void)user_data;

    (void)cplat_tracer_write(s_tracer, CPLAT_TRACE_LEVEL_INFO, NULL, "svcverify: on_stop");

    return 0;
}

static void on_event(const cplat_service_event_info *info, void *user_data)
{
    (void)user_data;

    (void)cplat_tracer_writef(s_tracer, CPLAT_TRACE_LEVEL_INFO, NULL, "svcverify: on_event type=%d", (int)info->type);
}

static void on_reload(void *user_data)
{
    (void)user_data;

    cplat_atomic_store_i32(&s_stalled, 1, CPLAT_MEMORY_ORDER_SEQ_CST);
    (void)cplat_tracer_write(s_tracer, CPLAT_TRACE_LEVEL_INFO, NULL, "svcverify: on_reload stalls on_run");
}
```
