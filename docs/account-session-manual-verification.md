# アカウントとセッションの実機検証手順

この手順書は、`cplat` のアカウント、起動ユーザーの指定、セッション、サービスの OS イベントを、Windows と Linux の実機で確かめる手順をまとめます。  
単体テストでは OS の関数を mock に置き換えるため、トークンの所有者、セッションへの表示、OS イベントの配送は実機でしか確かめられません。  
各項目 (M1 から M9) は、操作するコマンドと期待する表示を示します。手順どおりに操作すれば、合否を判定できます。

## 目的

Table: 検証項目と対象環境

| 項目 | 環境 | 確かめること |
|---|---|---|
| M1 | Windows、Linux | 現在のユーザーの識別子と名前が OS のツールの表示と一致し、名前と識別子の変換が往復する |
| M2 | Windows の LocalSystem のサービス | パスワードによるログオンと S4U のトークンで、コンソールのプログラムを対象のユーザーとして起動できる。フラグありの場合に `USERPROFILE` が対象のユーザーの値になる |
| M3 | Windows の一般ユーザーと、管理者として実行したプロセス | 名前とパスワードの指定で起動でき、誤ったパスワードで `CPLAT_ERR_PERMISSION_DENIED` になる。管理者のプロセスからのトークンでの起動は `CPLAT_ERR_PERMISSION_DENIED` になる |
| M4 | Linux の root | 識別子から得たトークンで起動したプロセスの uid、gid、補助グループが `id <ユーザー>` と一致する。root 以外では起動が `CPLAT_ERR_PERMISSION_DENIED` になる |
| M5 | Windows のサービスとログイン中のユーザー | セッションの列挙が `query session` と一致し、ログイン中のユーザーの画面にメモ帳が表示される |
| M6 | Windows、UAC が有効な管理者のセッション | LIMITED の整合性レベルが Medium、ELEVATED が High になり、確認画面が出ない。管理者でないセッションの ELEVATED は `CPLAT_ERR_NOT_FOUND` になる |
| M7 | Windows のサービスと別のローカル ユーザー | パスワードによるログオンと S4U の両方で、別ユーザーのメモ帳がログイン中のユーザーの画面に表示される。`cplat_account_token_windows_logon()` のトークンは `CPLAT_ERR_PERMISSION_DENIED` になる |
| M8 | Linux の root のサービスと GNOME のセッション | セッションの列挙が `loginctl list-sessions` と一致し、ログイン中のユーザーとして GUI のプログラムを起動できる |
| M9 | Windows と Linux のサービス (`cplatverify service-events`) | ログオン、ログオフ、切断と再接続、ロックとロック解除のイベントが、セッション識別子とユーザーを伴って出力ファイルに出る |

この手順書は、実施日、環境、項目ごとの合否と観察した値の記録を、ユーザーまたは実施者が別に残す前提で書いています。  
記録の形は、後述の「結果の記録」の表を使えます。

## 必要な環境

### 共通

- 検証の対象とする `libcplat` を、リポジトリ ルートで `make -C app/cplat` によりビルドしてあること。アカウント、セッション、起動ユーザーの指定、サービスのイベントの各実装が入った版であること。
- 検証用のサービスの登録、ユーザーの作成、セッションの操作に使う管理者権限 (Windows の管理者、Linux の `sudo`)。
- 検証は、実験用の PC または仮想マシンで行うことを勧めます。ユーザーとサービスを作成して削除するためです。

### Windows

- OS の版は [cplat の前提](prerequisites.md) に従います。ドメインに参加していない PC を前提にします。
- Visual Studio または Build Tools の MSVC (`cl`)。手順では、x64 の開発者向け PowerShell (Developer PowerShell for VS) を使います。
- 管理者として実行する PowerShell。
- コンソールにサインインできる、次のローカル ユーザー。
    - 管理者のユーザー (UAC が有効なこと)。M6 と M9 に使います。操作する人が使っている管理者のアカウントで構いません。
    - 管理者でない一般ユーザー `cplatv2`。M3、M5、M6、M9 に使います。準備で作成します。
    - 起動の対象になる一般ユーザー `cplatv1`。M2、M3、M7 に使います。準備で作成します。
- コンソールで別のユーザーとして同時にサインインできること (ユーザーの切り替え)。

### Linux

- systemd が動き、`sudo` を使える Linux。GNOME のデスクトップへ、ユーザーとしてログインしてあること (M8 と M9)。
- `gcc`、`systemd-run`、`loginctl`、`journalctl`、`useradd`。
- 画面を前面にする操作のため、実機のコンソール (または仮想マシンの画面) を操作できること。SSH だけでは、M8 の表示と M9 の仮想端末の切り替えを確かめられません。

## 準備

### リポジトリの場所と作業ディレクトリ

リポジトリの場所と、検証用のファイルを置く一時ディレクトリを決めます。  
一時ディレクトリは、検証が終わったら「後始末」で削除します。リポジトリ内には作りません。

Linux では、次のとおりにします。

```bash
export REPO=/home/user/c-modernization-kit    # リポジトリのルート
export WORK=$(mktemp -d /var/tmp/cplatverify.XXXXXX)
echo "$WORK"
```

Windows では、次のとおりにします。ほかのユーザーが書き込む出力ファイルを置くため、ディレクトリの権限を設定します。

```powershell
$Repo = 'C:\work\c-modernization-kit'    # リポジトリのルート
New-Item -ItemType Directory -Path C:\cplatverify | Out-Null
icacls C:\cplatverify /grant 'Users:(OI)(CI)M' | Out-Null
```

### 検証用のユーザーの作成

Windows では、管理者の PowerShell で次のユーザーを作成します。パスワードは検証専用の値です。名前とパスワードは、Windows のコマンド ライン引数の文字コードの都合で、ASCII の文字だけにしてください。

```powershell
net user cplatv1 Cplat-Verify-1 /add
net user cplatv2 Cplat-Verify-1 /add
(Get-LocalUser cplatv1).SID.Value
(Get-LocalUser cplatv2).SID.Value
```

2 つの `net user` が `The command completed successfully.` を表示し、続く 2 行に `S-1-5-21-` で始まる SID が表示されれば成功です。

Linux では、M4 の補助グループの確認に使うユーザーを作成します。パスワードは設定しません。

```bash
sudo groupadd cplatvgrp
sudo useradd -m -s /bin/bash -G cplatvgrp cplatv1
id cplatv1
```

`id cplatv1` が、`groups=` に `cplatv1` と `cplatvgrp` を含む行を表示すれば成功です。

### 検証用プログラムのビルド

検証用のプログラム `cplatverify` は、この手順書の付録のソースをそのままファイルに保存して、一時ディレクトリでビルドして使います。  
リポジトリには加えません。ソースは、`cplat` の公開ヘッダー (`cplat/account/`、`cplat/session/`、`cplat/runtime/process.h`、`cplat/service/service.h`) の関数と型だけを使います。

Table: `cplatverify` のサブコマンド

| サブコマンド | 内容 | 使う項目 |
|---|---|---|
| `whoami [名前]` | 現在のユーザーと主グループの識別子と名前を表示し、往復の変換を確かめる。名前を指定すると、その名前の識別子も表示する | M1 |
| `sessions` | `cplat_session_enumerate()` の結果と、アクティブなコンソールのセッションを表示する | M5、M8 |
| `start <logon\|from-id\|cred> --user 名前 [--password パスワード] [--load-env] [--stdio null] -- コマンド 引数...` | `cplat_process_start()` で別のユーザーとして起動する | M2、M3、M4 |
| `sstart <open-user\|logon\|from-id\|account-logon> --session ID [--elevation limited\|elevated] [--user 名前] [--password パスワード] [--env KEY=VALUE]... [--wait 秒] [--stdio null] -- コマンド 引数...` | `cplat_session_process_start()` でセッション上に起動する。`--session` を省略すると、アクティブなコンソールのセッション | M5、M6、M7、M8 |
| `service 引数ファイル 出力ファイル` | Windows のサービスとして動き、引数ファイル (1 行 1 引数) のサブコマンドを実行して、結果を出力ファイルへ書く | M2、M5、M6、M7 (Windows の LocalSystem) |
| `service-events 出力ファイル` | サービスとして動き、停止の要求まで待って、受けた OS イベントを ASCII の 1 行ずつ出力ファイルへ追記する | M9 |

`start` の方式は、`logon` が `cplat_account_token_windows_logon()` のトークン (Windows 専用)、`from-id` が `cplat_account_token_from_id()` のトークン (Windows は S4U)、`cred` が `cplat_process_windows_start_with_logon()` (Windows 専用) です。  
`sstart` の方式は、`open-user` が通常なら `cplat_session_token_open_user()`、昇格なら `cplat_session_windows_token_open_elevated()` (Windows 専用)、`logon` が `cplat_session_windows_token_logon()` (Windows 専用)、`from-id` が `cplat_session_windows_token_from_id()` (Windows 専用) のトークンです。`account-logon` は、セッション向けでない `cplat_account_token_windows_logon()` のトークン (Windows 専用) を `cplat_session_process_start()` へ渡します。  
各サブコマンドは、呼び出しの結果を `名前: result=<値> (<結果コード名>)` の形で表示します。`start` と `sstart` は、子プロセスの終了を `--wait` の秒数 (既定 30 秒、0 は待たない) まで待ち、`exit_code=<値>` を表示します。異常終了した場合は、`exit_code=<値>` の代わりに `abnormal_code=<値>` を表示します。

#### Linux

付録のソースを `$WORK/cplatverify.c` に保存します。ビルド済みの `libcplat.so` は、`$REPO/app/cplat/prod/lib/libcplat.so` にあります。`libcplat.so` は、`app/cjson`、`app/zlib`、`app/openssl` の共有ライブラリに依存します。リンク時と実行時に、これらも同じ場所から読み込むよう、`-Wl,-rpath` を指定します。

```bash
cd "$WORK"
gcc -std=gnu11 -Wall -Wextra -O1 \
    -I"$REPO/app/cplat/prod/include" \
    cplatverify.c -o cplatverify \
    -L"$REPO/app/cplat/prod/lib" -lcplat \
    -Wl,-rpath,"$REPO/app/cplat/prod/lib" \
    -Wl,-rpath,"$REPO/app/cjson/prod/lib" \
    -Wl,-rpath,"$REPO/app/zlib/prod/lib" \
    -Wl,-rpath,"$REPO/app/openssl/prod/lib"
./cplatverify whoami
```

警告なしでビルドでき、最後のコマンドが `whoami: PASS` で終われば成功です。

`getenforce` で、SELinux の状態を確かめます。  
`Enforcing` の場合は、systemd から起動する実行ファイルのラベルを変えます。一時ディレクトリに作った実行ファイルは、そのままでは systemd から起動できないためです。

```bash
if [ "$(getenforce 2>/dev/null)" = "Enforcing" ]; then
    chcon -t bin_t "$WORK/cplatverify"
    ls -Z "$WORK/cplatverify"
fi
```

`Enforcing` の場合は、表示されたラベルが `bin_t` であれば成功です。`Permissive`、`Disabled`、または `getenforce` がない場合は、変更は不要です。

#### Windows

付録のソースを `C:\cplatverify\cplatverify.c` に UTF-8 で保存します。ビルド済みのインポート ライブラリは `$Repo\app\cplat\prod\lib\libcplat.lib` です。  
実行時には、`libcplat.dll` と、それが依存する `app/cjson`、`app/zlib`、`app/openssl` の DLL が必要です。各 app の `prod\lib` に出力された DLL を、`.exe` と同じディレクトリへ複製します。

```powershell
dir "$Repo\app\cplat\prod\lib\libcplat.lib", `
    "$Repo\app\cplat\prod\lib\libcplat.dll", `
    "$Repo\app\cjson\prod\lib\libcjson_app.dll", `
    "$Repo\app\zlib\prod\lib\libzlib_app.dll", `
    "$Repo\app\openssl\prod\lib\libcrypto-3-x64_app.dll", `
    "$Repo\app\openssl\prod\lib\libssl-3-x64_app.dll"
cd C:\cplatverify
cl /nologo /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS "/I$Repo\app\cplat\prod\include" cplatverify.c /link "/LIBPATH:$Repo\app\cplat\prod\lib" libcplat.lib
copy "$Repo\app\cplat\prod\lib\libcplat.dll" C:\cplatverify\
copy "$Repo\app\cjson\prod\lib\libcjson_app.dll" C:\cplatverify\
copy "$Repo\app\zlib\prod\lib\libzlib_app.dll" C:\cplatverify\
copy "$Repo\app\openssl\prod\lib\libcrypto-3-x64_app.dll" C:\cplatverify\
copy "$Repo\app\openssl\prod\lib\libssl-3-x64_app.dll" C:\cplatverify\
.\cplatverify.exe whoami
```

`cplatverify.exe` が作られ、最後のコマンドが `whoami: PASS` で終われば成功です。

### 検証用のサービスの登録 (Windows)

M2、M5、M6、M7 は、LocalSystem のサービスから `cplat` を呼びます。そのため、`cplatverify` を、サービス `cplatverify` として登録します。  
サービスは、起動するたびに `C:\cplatverify\args.txt` の内容をサブコマンドとして実行し、結果を `C:\cplatverify\out.txt` へ書いて終了します。登録は 1 回だけで、項目ごとに `args.txt` を書き換えて起動します。

```powershell
sc.exe create cplatverify binPath= "C:\cplatverify\cplatverify.exe service C:\cplatverify\args.txt C:\cplatverify\out.txt" start= demand obj= LocalSystem
```

`[SC] CreateService SUCCESS` が表示されれば成功です。  
続けて、次の関数を管理者の PowerShell に定義します。引数の配列を `args.txt` に書き、サービスを起動し、停止を待って `out.txt` を表示します。

```powershell
function Invoke-Verify {
    param([string[]]$Arguments)
    Set-Content -Path C:\cplatverify\args.txt -Value $Arguments -Encoding ascii
    Remove-Item C:\cplatverify\out.txt -ErrorAction SilentlyContinue
    sc.exe start cplatverify | Out-Null
    while ((sc.exe query cplatverify | Out-String) -notmatch 'STOPPED') { Start-Sleep -Seconds 1 }
    Get-Content C:\cplatverify\out.txt
}
Invoke-Verify 'whoami'
```

最後の呼び出しが、次の内容を表示すれば成功です。LocalSystem の SID は `S-1-5-18` です。

```text
current.real.user.id=S-1-5-18 current.real.user.name=NT AUTHORITY\SYSTEM
...
whoami: PASS
service_run: done result=0
```

> [!NOTE]
> `args.txt` に書いたパスワードは、後始末で削除します。検証専用のユーザーだけを使い、実在のアカウントのパスワードを書かないでください。

### root のサービスとしての実行 (Linux)

Linux の M4 と M8 は、root のサービスとして実行します。ユニットを登録せず、`systemd-run` で一時的なサービスとして実行します。  
`--pipe` で標準入出力を端末へつなぎ、`--wait` で終了まで待ち、`--collect` で終了後のユニットを自動的に消します。

```bash
sudo systemd-run --quiet --pipe --wait --collect "$WORK/cplatverify" whoami
```

最初の行が `current.real.user.id=0 current.real.user.name=root` で、最後が `whoami: PASS` であれば成功です。以降、この形を「root のサービスで実行」と呼びます。

## 項目ごとの手順と期待する結果

各項目の表示は、ユーザー名、識別子、セッション番号、プロセス番号を実機の値に読み替えて比較します。  
合否は、各項目の「合否の判定」の条件を、すべて満たした場合に合格とします。

### M1 現在のユーザーと名前の変換が OS の表示と一致する (Windows、Linux)

#### Linux

1. 一般ユーザーで、次を実行します。

    ```bash
    "$WORK/cplatverify" whoami cplatv1
    id -u; id -un; id -g; id -gn
    id -u cplatv1
    ```

2. root で実行します。

    ```bash
    sudo "$WORK/cplatverify" whoami
    ```

期待する表示は、次のとおりです。数値は例です。

```text
current.real.user.id=1000 current.real.user.name=alice
roundtrip id->name->id (alice): PASS
roundtrip id->string->id (1000): PASS
current.real.group.id=1000 current.real.group.name=alice
current.effective.user.id=1000 current.effective.user.name=alice
current.effective.group.id=1000 current.effective.group.name=alice
lookup_name: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
lookup.user.id=1001 lookup.user.name=cplatv1
roundtrip id->name->id (cplatv1): PASS
roundtrip id->string->id (1001): PASS
whoami: PASS
```

合否の判定は、次のとおりです。

- `current.real.user.id` が `id -u`、`current.real.user.name` が `id -un` と一致する。
- `current.real.group.id` と `current.real.group.name` が、`id -g` と `id -gn` と一致する。
- `lookup.user.id` が `id -u cplatv1` と一致する。
- 4 つの `roundtrip` の行がすべて `PASS` で、最後の行が `whoami: PASS` である。
- root での実行は、実 ID と実効 ID の両方で `id=0`、名前が `root` である。

#### Windows

1. 一般のコンソール (非管理者の PowerShell でも構いません) で、次を実行します。

    ```powershell
    C:\cplatverify\cplatverify.exe whoami cplatv1
    whoami /user
    (Get-LocalUser cplatv1).SID.Value
    ```

2. LocalSystem のサービスで実行します。

    ```powershell
    Invoke-Verify 'whoami'
    ```

期待する表示は、次のとおりです。SID とホスト名は例です。

```text
current.real.user.id=S-1-5-21-1111111111-2222222222-3333333333-1001 current.real.user.name=PC01\alice
roundtrip id->name->id (PC01\alice): PASS
roundtrip id->string->id (S-1-5-21-1111111111-2222222222-3333333333-1001): PASS
...
lookup.user.id=S-1-5-21-1111111111-2222222222-3333333333-1002 lookup.user.name=PC01\cplatv1
whoami: PASS
```

合否の判定は、次のとおりです。

- `current.real.user.id` が `whoami /user` の `SID` の列と一致し、`current.real.user.name` が `whoami /user` の `User Name` の列と、大文字小文字を除いて一致する。
- `lookup.user.id` が `(Get-LocalUser cplatv1).SID.Value` と一致する。
- 往復の 4 行がすべて `PASS` で、最後の行が `whoami: PASS` である。
- LocalSystem のサービスでは、`current.real.user.id` が `S-1-5-18` である。

### M2 LocalSystem のサービスから、対象のユーザーとしてコンソールのプログラムを起動する (Windows)

前提は、`cplatv1` が作成済みで、サービス `cplatverify` が登録済みであることです。`cplatv1` は一度もサインインしていなくて構いません。

1. 前回の出力を消します。

    ```powershell
    Remove-Item C:\cplatverify\m2-*.txt -ErrorAction SilentlyContinue
    ```

2. パスワードによるログオンのトークンで、ユーザーの環境を読み込む指定 (`--load-env`) を付けて起動します。子プロセスは、ユーザーと `USERPROFILE` をファイルへ書きます。

    ```powershell
    Invoke-Verify 'start','logon','--user','cplatv1','--password','Cplat-Verify-1','--load-env','--stdio','null','--','C:\Windows\System32\cmd.exe','/c','whoami /user > C:\cplatverify\m2-logon.txt & set USERPROFILE >> C:\cplatverify\m2-logon.txt'
    Get-Content C:\cplatverify\m2-logon.txt
    ```

3. S4U のトークン (`cplat_account_token_from_id()`) で、同じ確認をします。

    ```powershell
    Invoke-Verify 'start','from-id','--user','cplatv1','--load-env','--stdio','null','--','C:\Windows\System32\cmd.exe','/c','whoami /user > C:\cplatverify\m2-s4u.txt & set USERPROFILE >> C:\cplatverify\m2-s4u.txt'
    Get-Content C:\cplatverify\m2-s4u.txt
    ```

4. 参考として、フラグなしの場合の `USERPROFILE` を確かめます。合否には使いません。

    ```powershell
    Invoke-Verify 'start','from-id','--user','cplatv1','--stdio','null','--','C:\Windows\System32\cmd.exe','/c','set USERPROFILE > C:\cplatverify\m2-noenv.txt'
    Get-Content C:\cplatverify\m2-noenv.txt
    ```

期待する表示は、手順 2 の `Invoke-Verify` の出力と、`m2-logon.txt` の内容です。手順 3 も同じ形になります。ただし、1 行目の前に、`lookup_name: result=0 ...` と `account_token_from_id: result=0 ...` の行が加わります。

```text
account_token_windows_logon: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
token.user.id=S-1-5-21-1111111111-2222222222-3333333333-1002 token.user.name=PC01\cplatv1
process_start: result=0 (CPLAT_OK) detail.domain=0 detail.code=0 stage=0
child_pid=4321
exit_code=0
service_run: done result=0
```

```text
USER INFORMATION
----------------

User Name    SID
============ =============================================
pc01\cplatv1 S-1-5-21-1111111111-2222222222-3333333333-1002
USERPROFILE=C:\Users\cplatv1
```

合否の判定は、次のとおりです。

- 手順 2 と 3 の出力に、`process_start: result=0 (CPLAT_OK)` と `exit_code=0` がある。
- `m2-logon.txt` と `m2-s4u.txt` の `User Name` が `cplatv1` で、SID が `(Get-LocalUser cplatv1).SID.Value` と一致する。
- 両方のファイルで、`USERPROFILE=C:\Users\cplatv1` (対象のユーザーのプロファイル) と表示される。
- 補足として、`m2-noenv.txt` の `USERPROFILE` は、サービスの値 (`C:\Windows\system32\config\systemprofile`) になる場合があります。この値は記録だけ残します。

セキュリティ ログのイベント ID 4624 (ログオンの成功) に、`cplatv1` のログオンが記録されることも、補足の確認として使えます。

```powershell
Get-WinEvent -FilterHashtable @{LogName='Security'; Id=4624} -MaxEvents 20 | Where-Object { $_.Message -match 'cplatv1' } | Select-Object TimeCreated, Id
```

### M3 一般ユーザーと管理者が、名前とパスワードで別のユーザーとして起動する (Windows)

前提は、`cplatv1` と `cplatv2` が作成済みであることです。手順 1 と 2 は、管理者でない `cplatv2` でコンソールにサインインし、非管理者の PowerShell を開いて実行します。手順 3 から 5 は、管理者のユーザーでサインインし、管理者として実行した PowerShell で実行します。  
この経路は、Secondary Logon (`seclogon`) サービスが動いている必要があります。失敗する場合は、`Get-Service seclogon` で状態を確認します。

1. 前回の出力を消し、正しいパスワードで起動します。

    ```powershell
    Remove-Item C:\cplatverify\m3-*.txt -ErrorAction SilentlyContinue
    C:\cplatverify\cplatverify.exe start cred --user cplatv1 --password 'Cplat-Verify-1' --stdio null -- C:\Windows\System32\cmd.exe /c "whoami /user > C:\cplatverify\m3-ok.txt"
    Get-Content C:\cplatverify\m3-ok.txt
    ```

2. 誤ったパスワードで起動します。

    ```powershell
    C:\cplatverify\cplatverify.exe start cred --user cplatv1 --password 'wrong-password' --stdio null -- C:\Windows\System32\cmd.exe /c "whoami /user > C:\cplatverify\m3-ng.txt"
    Test-Path C:\cplatverify\m3-ng.txt
    ```

3. 管理者として実行した PowerShell で、パスワードによるログオンのトークンを指定して起動します。

    ```powershell
    C:\cplatverify\cplatverify.exe start logon --user cplatv1 --password 'Cplat-Verify-1' --stdio null -- C:\Windows\System32\cmd.exe /c "whoami /user > C:\cplatverify\m3-admin-token.txt"
    Test-Path C:\cplatverify\m3-admin-token.txt
    ```

4. 同じ PowerShell で、名前とパスワードを指定して起動します。

    ```powershell
    C:\cplatverify\cplatverify.exe start cred --user cplatv1 --password 'Cplat-Verify-1' --stdio null -- C:\Windows\System32\cmd.exe /c "whoami /user > C:\cplatverify\m3-admin-cred.txt"
    Get-Content C:\cplatverify\m3-admin-cred.txt
    ```

5. 同じ PowerShell で、`--stdio null` を付けずに起動し、子の標準出力と標準エラー出力を受け取ります。

    ```powershell
    $out = C:\cplatverify\cplatverify.exe start cred --user cplatv1 --password 'Cplat-Verify-1' -- C:\Windows\System32\cmd.exe /c "whoami /user & echo STDERR-LINE 1>&2" 2>&1 | ForEach-Object { "$($_.GetType().Name): $_" }
    $out
    ```

`cred` 方式はトークンを取得しないため、トークンの行は出ません。期待する表示は、手順 1 で次の 2 つ、手順 2 で 3 つ目です。手順 4 は、手順 1 と同じ表示です。

```text
process_windows_start_with_logon: result=0 (CPLAT_OK) detail.domain=0 detail.code=0 stage=0
child_pid=5120
exit_code=0
```

```text
User Name    SID
============ =============================================
pc01\cplatv1 S-1-5-21-1111111111-2222222222-3333333333-1002
```

```text
process_windows_start_with_logon: result=-4 (CPLAT_ERR_PERMISSION_DENIED) detail.domain=2 detail.code=1326 stage=2
False
```

手順 3 は、トークンの取得に成功し、起動だけが権限不足になります。

```text
account_token_windows_logon: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
...
process_start: result=-4 (CPLAT_ERR_PERMISSION_DENIED) detail.domain=2 detail.code=1314 stage=2
False
```

合否の判定は、次のとおりです。

- 手順 1 が `process_windows_start_with_logon: result=0 (CPLAT_OK)` と `exit_code=0` を表示し、`m3-ok.txt` の `User Name` が `cplatv1` である。
- 手順 2 が `process_windows_start_with_logon: result=-4 (CPLAT_ERR_PERMISSION_DENIED)` を表示し、`m3-ng.txt` が作られない (`False`)。
- 手順 3 が `process_start: result=-4 (CPLAT_ERR_PERMISSION_DENIED)` を表示し、`m3-admin-token.txt` が作られない (`False`)。
- 手順 4 が `process_windows_start_with_logon: result=0 (CPLAT_OK)` と `exit_code=0` を表示し、`m3-admin-cred.txt` の `User Name` が `cplatv1` である。
- 手順 5 の `$out` に、`User Name` が `cplatv1` の `String:` の行と、`ErrorRecord: STDERR-LINE` の行がある。

管理者のアカウントに「プロセス レベル トークンの置き換え」の特権を与えている場合は、手順 3 の起動が成功します。通常の設定の機器で確かめてください。

### M4 Linux の root が、識別子から得たトークンで起動し、id コマンドの表示と一致する (Linux)

前提は、`cplatv1` と補助グループ `cplatvgrp` が作成済みであることです。

1. 基準となる表示を確認します。

    ```bash
    id cplatv1
    ```

2. root のサービスで、識別子から得たトークンで `id` を起動します。

    ```bash
    sudo systemd-run --quiet --pipe --wait --collect "$WORK/cplatverify" start from-id --user cplatv1 -- /usr/bin/id
    ```

3. root 以外 (一般ユーザー) で、同じ起動をします。

    ```bash
    "$WORK/cplatverify" start from-id --user cplatv1 -- /usr/bin/id; echo "shell_exit=$?"
    ```

期待する表示は、次のとおりです。ID の数値は例です。

```text
uid=1001(cplatv1) gid=1001(cplatv1) groups=1001(cplatv1),1002(cplatvgrp)
```

```text
lookup_name: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
account_token_from_id: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
token.user.id=1001 token.user.name=cplatv1
process_start: result=0 (CPLAT_OK) detail.domain=0 detail.code=0 stage=0
child_pid=23456
uid=1001(cplatv1) gid=1001(cplatv1) groups=1001(cplatv1),1002(cplatvgrp)
exit_code=0
```

手順 3 は、ID の切り替えの権限がなく、起動が失敗します。`stage=2` はユーザーの切り替えの段階、`detail.code=1` は OS の `EPERM` を表します。プログラムは実行されません。

```text
lookup_name: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
account_token_from_id: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
token.user.id=1001 token.user.name=cplatv1
process_start: result=-4 (CPLAT_ERR_PERMISSION_DENIED) detail.domain=1 detail.code=1 stage=2
shell_exit=1
```

合否の判定は、次のとおりです。

- 手順 2 の `id` の出力が、手順 1 の `id cplatv1` と、`uid`、`gid`、`groups` の各 ID と名前が一致する。`groups` の並びは一致しなくて構いませんが、集合は一致すること。
- 手順 2 が `exit_code=0` である。
- 手順 3 が `process_start: result=-4 (CPLAT_ERR_PERMISSION_DENIED)` と `stage=2` を表示し、`child_pid` の行と `/usr/bin/id` の出力 (`uid=...`) が表示されない。

### M5 セッションの列挙と、ログイン中のユーザーの画面へのメモ帳の表示 (Windows)

前提は、コンソールに一般のユーザー (`cplatv2` など) がサインインしていることです。

1. セッションの一覧を、OS のツールとサービスの両方で表示します。

    ```powershell
    query session
    Invoke-Verify 'sessions'
    ```

2. コンソールのセッションの番号を `query session` の `ID` の列から読み、その番号を `--session` に指定して、ログイン中のユーザーのトークンでメモ帳を起動します。次の例では、番号が 1 です。

    ```powershell
    Invoke-Verify 'sstart','open-user','--elevation','limited','--session','1','--wait','0','--stdio','null','--','C:\Windows\System32\notepad.exe'
    tasklist /v /fi "imagename eq notepad.exe"
    ```

期待する表示は、次のとおりです。番号、ユーザー名、状態は例です。

```text
 SESSIONNAME       USERNAME                 ID  STATE   TYPE        DEVICE
 services                                    0  Disc
>console           cplatv2                   1  Active
 rdp-tcp                                 65536  Listen
```

```text
session_enumerate: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
session.count=2
session[0].id=0 state=NO_USER remote=0
session[0].user.id=- session[0].user.name=-
session[1].id=1 state=ACTIVE remote=0
session[1].user.id=S-1-5-21-1111111111-2222222222-3333333333-1003 session[1].user.name=PC01\cplatv2
active_console=1
```

手順 2 の `Invoke-Verify` は、`target_session=1`、`token.user.id=...` (`cplatv2` の SID)、`session_process_start: result=0 (CPLAT_OK)`、`child_pid=...` を表示します。`tasklist /v` は、次の形の行を表示します。

```text
notepad.exe   6789 Console    1    12,345 K Running   PC01\cplatv2    0:00:00 無題 - メモ帳
```

合否の判定は、次のとおりです。

- `sessions` の出力が、`query session` の `ID` と、ユーザーの有無と状態に一致する。`Active` は `ACTIVE`、ユーザーがいる `Disc` は `DISCONNECTED`、ユーザーがいないセッション (`services` など) は `NO_USER` である。`rdp-tcp` のように `Listen` のセッションは、列挙の対象ではない。
- `session[N].user.name` が、`query session` の `USERNAME` と一致する。
- `active_console` が、`query session` で `>console` を付けた行の `ID` と一致する。
- 手順 2 で、ログイン中のユーザーの画面にメモ帳が表示される。`tasklist /v` の `Session#` が対象の番号で、`User Name` が `cplatv2` である。

確認が済んだら、メモ帳を画面から閉じます。残った場合は、`tasklist` に表示された `child_pid` を指定して `taskkill /pid <番号> /f` で終了します。

### M6 UAC が有効な管理者のセッションで、LIMITED と ELEVATED のトークンを使い分ける (Windows)

前提は、コンソールに UAC が有効な管理者のユーザーがサインインしていることです。  
`query session` で、その管理者のセッションの番号を確認します。次の例では 1 です。

1. 前回の出力を消し、LIMITED のトークンで起動します。

    ```powershell
    Remove-Item C:\cplatverify\m6-*.txt -ErrorAction SilentlyContinue
    Invoke-Verify 'sstart','open-user','--elevation','limited','--session','1','--stdio','null','--','C:\Windows\System32\cmd.exe','/c','whoami /groups > C:\cplatverify\m6-limited.txt'
    ```

2. ELEVATED のトークンで起動します。このとき、管理者のセッションの画面に UAC の確認画面が出ないことを目で確認します。

    ```powershell
    Invoke-Verify 'sstart','open-user','--elevation','elevated','--session','1','--stdio','null','--','C:\Windows\System32\cmd.exe','/c','whoami /groups > C:\cplatverify\m6-elevated.txt'
    ```

3. 整合性レベルを比べます。

    ```powershell
    Select-String -Path C:\cplatverify\m6-limited.txt, C:\cplatverify\m6-elevated.txt -Pattern 'Mandatory Level'
    ```

4. 管理者でないユーザー (`cplatv2`) のセッションへ切り替えてサインインします。`query session` でそのセッションの番号を確認します。次の例では 2 です。ELEVATED で起動します。

    ```powershell
    Invoke-Verify 'sstart','open-user','--elevation','elevated','--session','2','--stdio','null','--','C:\Windows\System32\cmd.exe','/c','whoami /groups > C:\cplatverify\m6-nonadmin.txt'
    Test-Path C:\cplatverify\m6-nonadmin.txt
    ```

期待する表示は、次のとおりです。手順 3 は、2 行を表示します。行番号は環境により異なります。

```text
C:\cplatverify\m6-limited.txt:11:Mandatory Label\Medium Mandatory Level  Label  S-1-16-8192
C:\cplatverify\m6-elevated.txt:11:Mandatory Label\High Mandatory Level    Label  S-1-16-12288
```

手順 4 は、次の形です。

```text
target_session=2
session_windows_token_open_elevated: result=-6 (CPLAT_ERR_NOT_FOUND) detail.domain=0 detail.code=0
service_run: done result=1
False
```

合否の判定は、次のとおりです。

- 手順 1 と 2 が、`session_process_start: result=0 (CPLAT_OK)` と `exit_code=0` を表示する。
- 手順 3 で、`m6-limited.txt` が `Medium Mandatory Level` (`S-1-16-8192`)、`m6-elevated.txt` が `High Mandatory Level` (`S-1-16-12288`) を含む。
- 手順 2 の間、UAC の確認画面が出ない。
- 手順 4 が `session_windows_token_open_elevated: result=-6 (CPLAT_ERR_NOT_FOUND)` を表示し、`m6-nonadmin.txt` が作られない (`False`)。

### M7 別のローカル ユーザーのメモ帳を、ログイン中のユーザーの画面に表示する (Windows)

前提は、コンソールに `cplatv2` (または M5 と同じ一般のユーザー) がサインインしていて、`cplatv1` が別のユーザーとして存在することです。  
セッションの番号は `query session` で確認します。次の例では 1 です。

1. パスワードによるログオンのトークンで、メモ帳を起動します。

    ```powershell
    Invoke-Verify 'sstart','logon','--user','cplatv1','--password','Cplat-Verify-1','--session','1','--wait','0','--stdio','null','--','C:\Windows\System32\notepad.exe'
    tasklist /v /fi "imagename eq notepad.exe"
    ```

2. 手順 1 のメモ帳を閉じてから、S4U のトークンで同じ確認をします。

    ```powershell
    Invoke-Verify 'sstart','from-id','--user','cplatv1','--session','1','--wait','0','--stdio','null','--','C:\Windows\System32\notepad.exe'
    tasklist /v /fi "imagename eq notepad.exe"
    ```

3. セッション向けでないトークン (`cplat_account_token_windows_logon()`) を渡します。

    ```powershell
    Invoke-Verify 'sstart','account-logon','--user','cplatv1','--password','Cplat-Verify-1','--session','1','--wait','0','--stdio','null','--','C:\Windows\System32\notepad.exe'
    tasklist /v /fi "imagename eq notepad.exe"
    ```

期待する表示は、手順 1 と 2 で次のとおりです。

```text
target_session=1
session_windows_token_logon: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
token.user.id=S-1-5-21-1111111111-2222222222-3333333333-1002 token.user.name=PC01\cplatv1
session_process_start: result=0 (CPLAT_OK) detail.domain=0 detail.code=0 stage=0
child_pid=7001
```

手順 2 の方式は、1 行目の `session_windows_token_logon` が `session_windows_token_from_id` になります。  
`tasklist /v` は、`Session#` が `1`、`User Name` が `PC01\cplatv1` のメモ帳の行を表示します。

手順 3 は、次の形です。

```text
target_session=1
account_token_windows_logon: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
token.user.id=S-1-5-21-1111111111-2222222222-3333333333-1002 token.user.name=PC01\cplatv1
session_process_start: result=-4 (CPLAT_ERR_PERMISSION_DENIED) detail.domain=0 detail.code=0 stage=1
```

合否の判定は、次のとおりです。

- 手順 1 と 2 のそれぞれで、`session_process_start: result=0 (CPLAT_OK)` が表示され、`cplatv2` の画面にメモ帳が表示される。
- 手順 1 と 2 のそれぞれで、`tasklist /v` の `User Name` が `cplatv1`、`Session#` が対象の番号である。
- 手順 3 が `session_process_start: result=-4 (CPLAT_ERR_PERMISSION_DENIED)` を表示し、`tasklist` に新しいメモ帳が増えない。

確認が済んだら、各メモ帳を閉じます。残った場合は、`child_pid` を指定して `taskkill /pid <番号> /f` で終了します。

### M8 セッションの列挙と、ログイン中のユーザーとしての GUI の起動 (Linux)

前提は、GNOME のデスクトップにユーザー (以下 `<ユーザー>`) がログインしていて、画面が前面にあることです。

1. 基準となる表示を確認します。

    ```bash
    loginctl list-sessions
    loginctl show-seat seat0 -p ActiveSession
    loginctl show-session <セッション> -p Class -p State -p Type -p Name
    ```

2. root のサービスで、セッションを列挙します。

    ```bash
    sudo systemd-run --quiet --pipe --wait --collect "$WORK/cplatverify" sessions
    ```

3. root のサービスで、環境変数を補わずに GUI のプログラムを起動します。起動の可否と、足りなかった変数を記録します。`<セッション>` は、手順 1 で確認した GNOME のセッションの ID です。

    ```bash
    sudo systemd-run --quiet --pipe --wait --collect "$WORK/cplatverify" sstart open-user --elevation limited --session <セッション> --wait 120 -- /usr/bin/gnome-calculator
    ```

4. 手順 3 で表示されなかった場合は、次の変数を補って再実行します。`WAYLAND_DISPLAY` や `XAUTHORITY` など、環境に応じて `env_overrides` (`--env`) で補います。値は、ログイン中のセッションから読み取ります。

    ```bash
    ls /run/user/$(id -u <ユーザー>)/ | grep wayland
    sudo tr '\0' '\n' < /proc/$(pgrep -u <ユーザー> -n gnome-shell)/environ | grep -E '^(WAYLAND_DISPLAY|DISPLAY|XAUTHORITY)='
    ```

    読み取った値を、次のように指定します。

    ```bash
    sudo systemd-run --quiet --pipe --wait --collect "$WORK/cplatverify" sstart open-user --elevation limited --session <セッション> --wait 120 --env WAYLAND_DISPLAY=<値> --env XAUTHORITY=<値> -- /usr/bin/gnome-calculator
    ```

5. 手順 3 または 4 の実行中 (120 秒以内) に、別の端末で、起動したプロセスの所有者と環境を確認します。`<child_pid>` は、`child_pid=` の値です。

    ```bash
    ps -o user=,uid=,pid=,cmd= -C gnome-calculator
    sudo tr '\0' '\n' < /proc/<child_pid>/environ | grep -E '^(XDG_SESSION_ID|XDG_RUNTIME_DIR|DBUS_SESSION_BUS_ADDRESS|DISPLAY|WAYLAND_DISPLAY|XAUTHORITY|HOME|USER)='
    ```

期待する表示は、手順 1 と 2 で次のとおりです。ID の数値は例です。`loginctl list-sessions` の `c1` は、ログイン画面 (greeter) のセッションです。

```text
SESSION  UID USER  SEAT  TTY
      2 1000 alice seat0 tty2
     c1  120 gdm   seat0 tty1
```

```text
session_enumerate: result=0 (CPLAT_OK) detail.domain=0 detail.code=0
session.count=2
session[0].id=2 state=ACTIVE remote=0
session[0].user.id=1000 session[0].user.name=alice
session[1].id=c1 state=NO_USER remote=0
session[1].user.id=- session[1].user.name=-
active_console=2
```

手順 5 の環境の表示は、次の形です。

```text
XDG_SESSION_ID=2
XDG_RUNTIME_DIR=/run/user/1000
DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus
HOME=/home/alice
USER=alice
```

合否の判定は、次のとおりです。

- 手順 2 の `session[N].id`、`user.id`、`user.name` が、`loginctl list-sessions` の `SESSION`、`UID`、`USER` と一致する。`loginctl` の `Class` が `user` と `greeter` のセッションだけが対象で、`manager` は含まれない。`state` は、`loginctl show-session` の `State` が `active` の場合は `ACTIVE`、`online` の場合は `DISCONNECTED` に一致する。
- `active_console` が `loginctl show-seat seat0 -p ActiveSession` の値と一致する。
- 手順 3 または 4 で、ログイン中のユーザーの画面に電卓が表示され、手順 5 の `ps` の `USER` が `<ユーザー>` である。
- 手順 5 の環境に、`XDG_SESSION_ID`、`XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS`、`HOME`、`USER` がセッションのユーザーの値で入っている。

手順 3 で電卓が表示されず、手順 4 で表示された場合は、補った変数の名前と値を記録します。これは、補う変数が環境に依存することの確認であり、不合格ではありません。両方で表示されない場合は不合格です。  
実行時間 (120 秒) が過ぎると、`wait: result=-12 (CPLAT_ERR_TIMEOUT)` が表示され、サービスの終了とともに電卓が終了します。

### M9 サービスのセッションのイベントが、セッション識別子とユーザーを伴って出力ファイルに出る (Windows、Linux)

付録の `cplatverify` の `service-events` サブコマンドを使います。イベントの種類と OS の通知の対応は、[サービス イベントのタイミング](service-events.md) を参照してください。  
`cplatverify service-events <出力ファイル>` は、`on_event` で受けたイベントを 1 行ずつ ASCII で `<出力ファイル>` へ追記し、行ごとにフラッシュします。行の形式は次のとおりです。

```text
service_event: type=<種別> session=<セッション識別子> user=<ユーザーの識別子>
```

`<種別>` は、`CPLAT_SERVICE_EVENT_` を除いた名前 (`SESSION_LOGON`、`SESSION_LOGOFF`、`SESSION_CONNECT`、`SESSION_DISCONNECT`、`SESSION_LOCK`、`SESSION_UNLOCK` など) です。ユーザーが不明な場合とセッション以外のイベントは `user=-`、セッション識別子が空の場合は `session=-` になります。

Table: M9 の操作と期待するイベントの対応

| 操作 | 期待する `type` | Windows の通知 | Linux の通知 |
|---|---|---|---|
| 別のユーザーでサインインする | `SESSION_LOGON` | `WTS_SESSION_LOGON` | `SessionNew` |
| 画面を別のセッションへ切り替える (切断) | `SESSION_DISCONNECT` | `WTS_CONSOLE_DISCONNECT` | `Active` が偽になる変化 |
| 元のセッションへ戻る (再接続) | `SESSION_CONNECT` | `WTS_CONSOLE_CONNECT` | `Active` が真になる変化 |
| 画面をロックする | `SESSION_LOCK` | `WTS_SESSION_LOCK` | `LockedHint` が真になる変化 |
| ロックを解除する | `SESSION_UNLOCK` | `WTS_SESSION_UNLOCK` | `LockedHint` が偽になる変化 |
| サインアウトする | `SESSION_LOGOFF` (ユーザーを伴う) | `WTS_SESSION_LOGOFF` | `SessionRemoved` |

#### Linux

1. `systemd-run` で、`cplatverify service-events` を一時的なサービスとして起動し、出力ファイルを監視します。端末を 2 つ使います。

    ```bash
    sudo systemd-run --unit=cplatverify-events --property=Type=notify "$WORK/cplatverify" service-events "$WORK/events.txt"
    systemctl status cplatverify-events --no-pager
    ```

    端末 1 で、出力ファイルを監視します。

    ```bash
    tail -F "$WORK/events.txt"
    ```

    端末 2 で、`systemd-logind` が記録するセッションの開始と終了を監視します。これが、セッション識別子とユーザーの基準になります。

    ```bash
    journalctl -u systemd-logind -f
    ```

2. 実機のコンソールで、表の操作を順に行います。仮想端末の切り替えは `Ctrl+Alt+F3` で別の仮想端末へ移り、GNOME のセッションの仮想端末へは、`loginctl list-sessions` の `TTY` の列に表示された番号の `Ctrl+Alt+F<番号>` で戻ります。
    1. `Ctrl+Alt+F3` で仮想端末 3 へ移り、別のユーザー (`cplatv1` など。パスワードを設定していない場合は `sudo passwd cplatv1` で設定します) でログインします。GNOME のセッションの切断と、仮想端末 3 のログオンになります。
    2. 仮想端末 3 でログアウトします (`exit`)。ログオフになります。
    3. `TTY` の列の番号に対応する `Ctrl+Alt+F<番号>` で、GNOME のセッションへ戻ります。再接続になります。
    4. `loginctl lock-session <セッション>` で画面をロックし、パスワードを入力してロックを解除します。ロックとロック解除になります。

3. 操作が終わったら、サービスを停止します。

    ```bash
    sudo systemctl stop cplatverify-events
    ```

期待する表示は、`journalctl` に次のような行が出て、同じセッション ID とユーザーが `$WORK/events.txt` に出る形です。

```text
systemd-logind[812]: New session 7 of user cplatv1.
systemd-logind[812]: Session 7 logged out. Waiting for processes to exit.
systemd-logind[812]: Removed session 7.
```

`$WORK/events.txt` には、操作ごとに次の形の行が出ます。

```text
service_event: type=SESSION_DISCONNECT session=2 user=1000
service_event: type=SESSION_LOGON session=7 user=1001
service_event: type=SESSION_LOGOFF session=7 user=1001
service_event: type=SESSION_CONNECT session=2 user=1000
service_event: type=SESSION_LOCK session=2 user=1000
service_event: type=SESSION_UNLOCK session=2 user=1000
```

合否の判定は、次のとおりです。

- 操作ごとに、表の「期待する `type`」に対応する行が 1 行ずつ、操作の順に出る。
- 行の `session=` の値が、`journalctl` の `New session` と `Removed session` の番号、または `loginctl list-sessions` の `SESSION` と一致する。
- 行の `user=` の値が、`id -u <ユーザー>` の値と一致する。
- `SESSION_LOGOFF` の行に、`user=` の値が入っている (`SessionRemoved` の時点でも、ログオンの時点に記録した値が出る)。
- `SESSION_LOCK` と `SESSION_UNLOCK` が出ない環境 (`LockedHint` の通知が届かない環境) は、不合格ではなく、制約として記録します。

#### Windows

1. 管理者の PowerShell で、別のサービス `cplatverify-events` を登録して起動します。既存のサービス `cplatverify` は `service` サブコマンドの起動引数で登録済みのため、M9 では使いません。

    ```powershell
    sc.exe create cplatverify-events binPath= "C:\cplatverify\cplatverify.exe service-events C:\cplatverify\events.txt" start= demand obj= LocalSystem
    sc.exe start cplatverify-events
    sc.exe query cplatverify-events
    ```

    `sc.exe query` が `STATE : 4  RUNNING` を表示すれば成功です。続けて、出力ファイルを監視します。

    ```powershell
    Get-Content C:\cplatverify\events.txt -Wait -Tail 20
    ```

2. 実機のコンソールで、表の操作を順に行います。
    1. ユーザーの切り替えで、別のユーザー (`cplatv1`) でサインインします (ログオンと、元のセッションの切断)。
    2. `cplatv1` のセッションで `Win+L` を押して画面をロックし、パスワードを入力して解除します (ロックとロック解除)。
    3. `cplatv1` からサインアウトします (ログオフ)。
    4. 元のセッションへ戻ります (再接続)。

3. 基準となる表示を、管理者の PowerShell で確認します。

    ```powershell
    query session
    Get-WinEvent -LogName 'Microsoft-Windows-TerminalServices-LocalSessionManager/Operational' -MaxEvents 20 | Format-List TimeCreated, Id, Message
    ```

期待する表示は、`query session` の `ID` の列が `C:\cplatverify\events.txt` に出る `session=` と一致し、`Get-WinEvent` の `Message` にセッションの番号とユーザーが出る形です。  
このログは環境によっては取得できない場合があります。その場合は、`query session` の状態の変化で代えます。

合否の判定は、次のとおりです。

- 操作ごとに、表の「期待する `type`」に対応する行が 1 行ずつ、操作の順に出る。
- 行の `session=` の値が、`query session` の `ID` と一致する。
- 行の `user=` の値が、操作したユーザー (`whoami /user` の SID) と一致する。
- `SESSION_LOGOFF` の行に、`user=` の値が入っている。

## 後始末

検証が終わったら、作成したものを次の順に削除します。ほかの項目の結果を再確認する場合は、削除の前に済ませます。

### Windows

管理者の PowerShell で実行します。

```powershell
# 検証用のサービスの停止と削除
sc.exe stop cplatverify
sc.exe delete cplatverify

# イベント検証用のサービスの停止と削除
sc.exe stop cplatverify-events
sc.exe delete cplatverify-events

# 検証用のユーザーの削除 (サインインしている場合は、先にサインアウトする)
net user cplatv1 /delete
net user cplatv2 /delete

# ユーザーのプロファイルの削除
Get-CimInstance Win32_UserProfile | Where-Object { $_.LocalPath -match '\\cplatv[12]$' } | Remove-CimInstance

# 一時ディレクトリの削除 (args.txt に書いたパスワードも消える)
Remove-Item C:\cplatverify -Recurse -Force
```

残ったメモ帳があれば、`taskkill /pid <番号> /f` で終了してから削除します。  
`sc.exe query cplatverify` と `net user cplatv1` が「見つかりません」の旨を表示し、`Test-Path C:\cplatverify` が `False` であれば完了です。

### Linux

```bash
# イベント検証用のサービスの停止 (起動中の場合)
sudo systemctl stop cplatverify-events

# 検証用のユーザーとグループの削除 (ログインしている場合は、先にログアウトする)
sudo userdel -r cplatv1
sudo groupdel cplatvgrp

# 一時ディレクトリの削除
cd /
rm -rf "$WORK"
```

`systemd-run` の一時的なサービスは、`--collect` により終了後に消えます。`systemctl list-units 'run-*'` に残りがないことを確認します。  
`id cplatv1` が `no such user`、`systemctl status cplatverify-events` が `could not be found` を表示し、`ls "$WORK"` が失敗すれば完了です。

## 結果の記録

実施した項目は、次の形で記録します。不合格の項目は、観察した値、原因、扱い (修正、残課題、質問) を加えます。

Table: 結果の記録の様式

| 項目 | 実施日 | 環境 (OS の版、ドメインの参加の有無) | 合否 | 観察した値 |
|---|---|---|---|---|
| M1 (Windows) | 2026-12-21 (LocalSystem の再実施は 2026-12-22) | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | 一般ユーザー、名前の指定、LocalSystem (`S-1-5-18`、`NT AUTHORITY\SYSTEM`) のすべてで `whoami: PASS`。最初の実施では、名前からの識別子の取得が常に失敗し、LocalSystem の往復も失敗したため、cplat を修正して再実施した |
| M2 | 2026-12-21 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | `logon`、`from-id --load-env`、`from-id` のすべてが `CPLAT_OK`、`exit_code=0`。ユーザーと SID は `Get-LocalUser` と一致。`USERPROFILE` は、前の 2 つが `C:\Users\cplatv1`、`--load-env` なしの `from-id` が systemprofile。M1 の不具合 (名前からの識別子の取得の失敗) は `from-id` にも影響するため、cplat の修正の後の版で確認した |
| M3 | 2026-12-22 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | 標準ユーザーから、正しいパスワードで cplatv1 として起動。誤ったパスワードは `CPLAT_ERR_PERMISSION_DENIED` (-4)、詳細は 2/1326 |
| M3 (管理者からの起動) | 2026-12-26 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | 昇格した `cmk` のデスクトップのセッションで、手順 3 と 4 を実施。`start logon` は、トークンの取得が `CPLAT_OK`、`process_start` が `CPLAT_ERR_PERMISSION_DENIED` (-4) で、`m3-admin-token.txt` は作られない。`start cred` は `CPLAT_OK`、`exit_code=0` で、`m3-admin-cred.txt` のユーザーは `cplatv1`。加えて、昇格した親が作った 2 本のパイプを `CPLAT_PROCESS_STDIO_NATIVE_HANDLE` で指定する専用のプログラムと、手順 5 の親の標準ハンドルの継承の両方で、子の標準出力と標準エラー出力を別々に受け取れることを確認。SSH のセッションでは、起動は `CPLAT_OK` だが、子が出力の前に終了するため、出力の受け取りは確認できていない (cplat を使わない .NET の起動でも、子は `0xC0000142` で終了) |
| M4 |  |  |  |  |
| M5 | 2026-12-22 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | `sessions` の一覧と `active_console=3` が `query session` と一致。メモ帳は、ログイン中のユーザーのセッションに、そのユーザーを所有者として表示 |
| M6 | 2026-12-22 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | LIMITED は Medium、ELEVATED は High で、UAC の確認画面は出ない。管理者でないセッションの ELEVATED は `CPLAT_ERR_NOT_FOUND` (-6) でファイルは作られない。手順 4 の `detail` は 0/0 で、手順書の表示の例 (`detail.domain=2`) と異なるが、判定の条件には含まれない |
| M7 | 2026-12-22 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | `logon` と `from-id` の両方 (`--load-env` のありとなし) で、cplatv1 のメモ帳がログイン中のユーザーのセッションに表示。`account-logon` は `CPLAT_ERR_PERMISSION_DENIED` (-4) で、メモ帳は増えない |
| M8 | 2026-12-22 | Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252、GNOME)、ドメインの参加なし | 合格 | Wayland と Xorg の両方のセッションで、`sessions` の ID、ユーザー、`active_console` が `loginctl` と一致。Wayland は、環境変数を補わずに `gnome-calculator` がログイン中のユーザーの画面に表示された。Xorg は、補わない場合は `cannot open display` (終了コード 1)、`DISPLAY=:0` を補うと起動し、`DISPLAY` と `XAUTHORITY` を補った起動で画面の表示を確認。`XAUTHORITY` だけでは起動しない。子の所有者はセッションのユーザーで、`XDG_SESSION_ID`、`XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS`、`HOME`、`USER` はセッションのユーザーの値。時間切れの表示は `wait: result=-12 ((other))` で、手順書の `(CPLAT_ERR_TIMEOUT)` と異なるが、判定の条件には含まれない。SELinux が `Enforcing` のため、検証用のプログラムは `/tmp` ではなく `/var/tmp` の配下に置き、ラベルを `bin_t` に変えて確認した |
| M9 (Linux) | 2026-12-22 | Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252、GNOME)、ドメインの参加なし | 合格 | `SESSION_UNLOCK`、`SESSION_DISCONNECT`、`SESSION_LOGON`、`SESSION_LOGOFF`、`SESSION_CONNECT`、`SESSION_LOCK`、`SESSION_UNLOCK` が、操作の順に 1 行ずつ出た。セッション識別子は `systemd-logind` の記録と、`user=` は `id -u` と一致。`SESSION_LOGOFF` にもユーザーの識別子が入る。付録のプログラムは `service-events` で `cplat_service_prepare_run()` を呼ばず、そのままではサービスを開始できないため、呼び出しを加えた複製で確認。検証用のプログラムの場所とラベルは M8 と同じ |
| M9 (Linux、起動と停止だけ) | 2026-12-26 | Oracle Linux 8.10 (WSL2、systemd 239)、ドメインの参加なし | 合格 | 付録のソースを変えずにビルドし、手順 1 の `systemd-run` で `active (running)`、`NRestarts=0`。手順 3 の停止は終了コード 0 で、`Result=success`、一時的なサービスは残らない。手順 2 の画面の操作は行っていない |
| M9 (Linux、起動と停止、SSH のログオンとログオフ) | 2026-12-26 | Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252、GNOME)、ドメインの参加なし | 合格 | 付録のソースを変えずにビルドし、SELinux が `Enforcing` の状態で、手順書の `chcon` の後に手順 1 の `systemd-run` で `active (running)`。SSH の接続と切断で `SESSION_LOGON` と `SESSION_LOGOFF` が順に 1 行ずつ出て、`session=` は `systemd-logind` の記録と、`user=` は `id -u` と一致。停止は `Result=success`。仮想端末の切り替えと画面のロックは行っていない |
| M9 (Windows) | 2026-12-22 | Windows 11 Enterprise LTSC 24H2 (10.0.26100、Hyper-V の仮想マシン)、ドメインの参加なし | 合格 | `SESSION_LOGON`、`SESSION_LOCK`、`SESSION_UNLOCK`、`SESSION_LOGOFF` (cplatv1 の SID を伴う)、`SESSION_DISCONNECT`、`SESSION_CONNECT` が、OS のログのセッションの番号とユーザーに一致。ユーザーの切り替えの際に、元のセッションの `SESSION_LOCK` と、戻る際の `SESSION_UNLOCK` も届く。ログオフの後の切断と、サインインの画面だけのセッションは `user=-` |

## 付録 検証用プログラム cplatverify のソース

次のソースを、`cplatverify.c` として保存します。出力は ASCII だけで、`cplat` の公開 API だけを使います。

```c
/*
 * cplatverify.c: アカウント、セッション、プロセス起動の手動検証用プログラム。
 * 出力は、文字コードの差を避けるため ASCII だけにする。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cplat/account/account.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/service/service.h>
#include <cplat/session/session.h>
#include <cplat/session/session_id.h>
#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/account_token_windows.h>
    #include <cplat/runtime/process_windows.h>
    #include <cplat/session/session_windows.h>
#endif /* PLATFORM_WINDOWS */

#define MAX_ENV          16
#define MAX_SESSIONS     64
#define MAX_SERVICE_ARGS 64
#define WAIT_SECONDS     30
#define LINE_SIZE        2048

typedef struct options
{
    const char *mode;      /* 第 2 引数: トークンの取得方式 */
    const char *user;      /* --user */
    const char *password;  /* --password */
    const char *session;   /* --session (省略時はアクティブなコンソール) */
    const char *elevation; /* --elevation limited|elevated */
    int load_env;          /* --load-env */
    int no_user_env;       /* --no-user-env */
    int stdio_null;        /* --stdio null */
    int wait_seconds;      /* --wait 秒 (既定 30、0 は待たない) */
    int env_count;
    char *env[MAX_ENV + 1]; /* --env KEY=VALUE (NULL 終端) */
    char **command;         /* "--" の後ろ (NULL 終端) */
} options;

static const char *result_name(int result)
{
    switch (result)
    {
    case CPLAT_OK:
        return "CPLAT_OK";
    case CPLAT_ERR_UNKNOWN:
        return "CPLAT_ERR_UNKNOWN";
    case CPLAT_ERR_INVALID_ARGUMENT:
        return "CPLAT_ERR_INVALID_ARGUMENT";
    case CPLAT_ERR_UNSUPPORTED:
        return "CPLAT_ERR_UNSUPPORTED";
    case CPLAT_ERR_PERMISSION_DENIED:
        return "CPLAT_ERR_PERMISSION_DENIED";
    case CPLAT_ERR_NOT_FOUND:
        return "CPLAT_ERR_NOT_FOUND";
    case CPLAT_ERR_BUFFER_TOO_SMALL:
        return "CPLAT_ERR_BUFFER_TOO_SMALL";
    case CPLAT_ERR_LIMIT_EXCEEDED:
        return "CPLAT_ERR_LIMIT_EXCEEDED";
    case CPLAT_ERR_TIMEOUT:
        return "CPLAT_ERR_TIMEOUT";
    default:
        return "(other)";
    }
}

static int report(const char *what, int result, const cplat_error *detail)
{
    printf("%s: result=%d (%s) detail.domain=%d detail.code=%lu\n", what, result, result_name(result),
           (int)detail->domain, detail->code);
    return result;
}

/* 起動の結果を、失敗した段階とともに表示する。 */
static int report_start(const char *what, int result, cplat_process_start_stage stage, const cplat_error *detail)
{
    printf("%s: result=%d (%s) detail.domain=%d detail.code=%lu stage=%d\n", what, result, result_name(result),
           (int)detail->domain, detail->code, (int)stage);
    return result;
}

static const char *state_name(uint32_t state)
{
    switch (state)
    {
    case CPLAT_SESSION_STATE_ACTIVE:
        return "ACTIVE";
    case CPLAT_SESSION_STATE_DISCONNECTED:
        return "DISCONNECTED";
    case CPLAT_SESSION_STATE_NO_USER:
        return "NO_USER";
    default:
        return "OTHER";
    }
}

/* 識別子を「文字列表現」と「名前」で表示する。 */
static void describe_account(const char *label, const cplat_account_id *id)
{
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE];
    char name[CPLAT_ACCOUNT_NAME_SIZE];
    cplat_error detail;

    if (id->kind == CPLAT_ACCOUNT_KIND_NONE)
    {
        printf("%s.id=- %s.name=-\n", label, label);
        return;
    }
    if (cplat_account_id_to_string(text, sizeof(text), id) != CPLAT_OK)
    {
        strcpy(text, "(to_string failed)");
    }
    if (cplat_account_get_name(name, sizeof(name), &detail, id) != CPLAT_OK)
    {
        strcpy(name, "(get_name failed)");
    }
    printf("%s.id=%s %s.name=%s\n", label, text, label, name);
}

/* 識別子 -> 名前 -> 識別子、識別子 -> 文字列 -> 識別子 の往復を確かめる。 */
static int roundtrip(const cplat_account_id *id, cplat_account_kind kind)
{
    char name[CPLAT_ACCOUNT_NAME_SIZE];
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE];
    cplat_account_id from_name;
    cplat_account_id from_text;
    cplat_error detail;
    int failed = 0;

    if (cplat_account_get_name(name, sizeof(name), &detail, id) != CPLAT_OK ||
        cplat_account_lookup_name(name, kind, &from_name, &detail) != CPLAT_OK ||
        cplat_account_id_equals(id, &from_name) == 0)
    {
        failed = 1;
    }
    printf("roundtrip id->name->id (%s): %s\n", name, failed == 0 ? "PASS" : "FAIL");

    if (cplat_account_id_to_string(text, sizeof(text), id) != CPLAT_OK ||
        cplat_account_id_from_string(&from_text, text, kind) != CPLAT_OK ||
        cplat_account_id_equals(id, &from_text) == 0)
    {
        printf("roundtrip id->string->id (%s): FAIL\n", text);
        return 1;
    }
    printf("roundtrip id->string->id (%s): PASS\n", text);
    return failed;
}

/* whoami [名前]: 現在のユーザーと、指定した名前のユーザーの識別子を表示する。 */
static int cmd_whoami(const char *lookup)
{
    static const cplat_account_current whiches[] = {CPLAT_ACCOUNT_CURRENT_REAL, CPLAT_ACCOUNT_CURRENT_EFFECTIVE};
    static const char *const which_names[] = {"real", "effective"};
    cplat_account_id id;
    cplat_error detail;
    char label[64];
    int failed = 0;
    int i;

    for (i = 0; i < 2; i++)
    {
        if (cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, whiches[i], &id, &detail) != CPLAT_OK)
        {
            printf("current.%s.user: FAIL\n", which_names[i]);
            failed = 1;
            continue;
        }
        sprintf(label, "current.%s.user", which_names[i]);
        describe_account(label, &id);
        if (i == 0)
        {
            failed |= roundtrip(&id, CPLAT_ACCOUNT_KIND_USER);
        }
        if (cplat_account_get_current(CPLAT_ACCOUNT_KIND_GROUP, whiches[i], &id, &detail) == CPLAT_OK)
        {
            sprintf(label, "current.%s.group", which_names[i]);
            describe_account(label, &id);
        }
    }

    if (lookup != NULL)
    {
        int r = cplat_account_lookup_name(lookup, CPLAT_ACCOUNT_KIND_USER, &id, &detail);
        report("lookup_name", r, &detail);
        if (r == CPLAT_OK)
        {
            describe_account("lookup.user", &id);
            failed |= roundtrip(&id, CPLAT_ACCOUNT_KIND_USER);
        }
        else
        {
            failed = 1;
        }
    }
    printf("whoami: %s\n", failed == 0 ? "PASS" : "FAIL");
    return failed;
}

/* sessions: セッションを列挙し、アクティブなコンソールを表示する。 */
static int cmd_sessions(void)
{
    cplat_session_info infos[MAX_SESSIONS];
    cplat_session_id console_id;
    cplat_error detail;
    size_t count = 0;
    size_t i;
    int r;

    r = cplat_session_enumerate(infos, MAX_SESSIONS, &count, &detail);
    report("session_enumerate", r, &detail);
    printf("session.count=%u\n", (unsigned int)count);
    for (i = 0; i < count && i < MAX_SESSIONS; i++)
    {
        char label[96];

        printf("session[%u].id=%s state=%s remote=%d\n", (unsigned int)i, infos[i].session_id.text,
               state_name(infos[i].state), (infos[i].flags & CPLAT_SESSION_FLAG_REMOTE) != 0 ? 1 : 0);
        sprintf(label, "session[%u].user", (unsigned int)i);
        describe_account(label, &infos[i].user);
    }
    if (cplat_session_get_active_console(&console_id, &detail) == CPLAT_OK)
    {
        printf("active_console=%s\n", console_id.text);
    }
    else
    {
        report("session_get_active_console", CPLAT_ERR_NOT_FOUND, &detail);
    }
    return r == CPLAT_OK ? 0 : 1;
}

static int lookup_user_id(const char *user, cplat_account_id *id)
{
    cplat_error detail;
    int r;

    if (user == NULL)
    {
        printf("--user is required\n");
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    r = cplat_account_lookup_name(user, CPLAT_ACCOUNT_KIND_USER, id, &detail);
    return report("lookup_name", r, &detail);
}

/* 子プロセスの起動後の共通処理 (待機、終了の値の表示)。 */
static int finish_child(int start_result, cplat_process *child, const options *o)
{
    cplat_timespan timeout;
    uint32_t pid = 0;
    cplat_process_exit_status exit_status = {CPLAT_PROCESS_EXIT_KIND_NONE, EXIT_FAILURE, 0U};
    int r;

    if (start_result != CPLAT_OK)
    {
        return 1;
    }
    if (cplat_process_get_child_pid(child, &pid) == CPLAT_OK)
    {
        printf("child_pid=%u\n", (unsigned int)pid);
    }
    if (o->wait_seconds <= 0)
    {
        cplat_process_dispose(child);
        return 0;
    }
    (void)cplat_timespan_from_seconds(o->wait_seconds, &timeout);
    r = cplat_process_wait(child, timeout);
    if (r == CPLAT_OK)
    {
        r = cplat_process_get_exit_status(child, &exit_status);
    }
    if (r == CPLAT_OK && exit_status.kind == CPLAT_PROCESS_EXIT_KIND_ABNORMAL)
    {
        printf("abnormal_code=0x%08X\n", (unsigned int)exit_status.abnormal_code);
    }
    else if (r == CPLAT_OK)
    {
        printf("exit_code=%d\n", exit_status.exit_code);
    }
    else
    {
        printf("wait: result=%d (%s)\n", r, result_name(r));
    }
    cplat_process_dispose(child);
    return 0;
}

static void fill_process_options(cplat_process_options *po, const options *o)
{
    memset(po, 0, sizeof(*po));
    po->argv = o->command;
    po->env_overrides = o->env_count > 0 ? (char *const *)o->env : NULL;
    if (o->stdio_null != 0)
    {
        po->stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
        po->stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
        po->stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    }
}

static void print_token_user(const cplat_account_token *token)
{
    cplat_account_id id;
    cplat_error detail;

    if (cplat_account_token_get_id(token, &id, &detail) == CPLAT_OK)
    {
        describe_account("token.user", &id);
    }
}

/* start <logon|from-id|cred>: cplat_process_start() で別ユーザーとして起動する。 */
static int cmd_start(const options *o)
{
    cplat_process_options po;
    cplat_account_token *token = NULL;
    cplat_account_id id;
    cplat_process *child = NULL;
    cplat_process_start_stage stage;
    cplat_error detail;
    int r;

    if (o->command == NULL || o->command[0] == NULL)
    {
        printf("command after -- is required\n");
        return 2;
    }
    fill_process_options(&po, o);

    if (strcmp(o->mode, "logon") == 0)
    {
#if defined(PLATFORM_WINDOWS)
        r = cplat_account_token_windows_logon(o->user, o->password != NULL ? o->password : "", &token, &detail);
        if (report("account_token_windows_logon", r, &detail) != CPLAT_OK)
        {
            return 1;
        }
#else
        printf("account_token_windows_logon: unsupported on this platform\n");
        return 1;
#endif /* PLATFORM_WINDOWS */
    }
    else if (strcmp(o->mode, "from-id") == 0)
    {
        if (lookup_user_id(o->user, &id) != CPLAT_OK)
        {
            return 1;
        }
        r = cplat_account_token_from_id(&id, &token, &detail);
        if (report("account_token_from_id", r, &detail) != CPLAT_OK)
        {
            return 1;
        }
    }
    else if (strcmp(o->mode, "cred") == 0)
    {
#if defined(PLATFORM_WINDOWS)
        cplat_process_windows_logon_options lo;
        cplat_process_start_stage logon_stage;

        memset(&lo, 0, sizeof(lo));
        lo.name = o->user;
        lo.password = o->password != NULL ? o->password : "";
        lo.flags = o->load_env != 0 ? CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE : 0U;
        lo.process = po;

        r = cplat_process_windows_start_with_logon(&lo, &child, &logon_stage, &detail);
        report_start("process_windows_start_with_logon", r, logon_stage, &detail);
        return finish_child(r, child, o);
#else
        printf("process_windows_start_with_logon: unsupported on this platform\n");
        return 1;
#endif /* PLATFORM_WINDOWS */
    }
    else
    {
        printf("unknown mode: %s\n", o->mode);
        return 2;
    }
    if (token != NULL)
    {
        print_token_user(token);
        po.identity.token = token;
        if (o->load_env != 0)
        {
            po.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT;
        }
    }

    r = cplat_process_start(&po, &child, &stage, &detail);
    report_start("process_start", r, stage, &detail);
    r = finish_child(r, child, o);
    cplat_account_token_dispose(token);
    return r;
}

/* sstart <open-user|logon|from-id|account-logon>: cplat_session_process_start() でセッション上に起動する。 */
static int cmd_sstart(const options *o)
{
    cplat_session_process_options so;
    cplat_account_token *token = NULL;
    cplat_session_id session_id;
    cplat_account_id id;
    cplat_process *child = NULL;
    cplat_process_start_stage stage;
    cplat_error detail;
    int r;

    if (o->command == NULL || o->command[0] == NULL)
    {
        printf("command after -- is required\n");
        return 2;
    }
    if (o->session != NULL)
    {
        r = cplat_session_id_from_string(&session_id, o->session);
        if (r != CPLAT_OK)
        {
            printf("session_id_from_string: result=%d (%s)\n", r, result_name(r));
            return 1;
        }
    }
    else
    {
        r = cplat_session_get_active_console(&session_id, &detail);
        if (report("session_get_active_console", r, &detail) != CPLAT_OK)
        {
            return 1;
        }
    }
    printf("target_session=%s\n", session_id.text);

    if (strcmp(o->mode, "open-user") == 0)
    {
        if (o->elevation != NULL && strcmp(o->elevation, "elevated") == 0)
        {
#if defined(PLATFORM_WINDOWS)
            r = cplat_session_windows_token_open_elevated(&session_id, &token, &detail);
            if (report("session_windows_token_open_elevated", r, &detail) != CPLAT_OK)
            {
                return 1;
            }
#else
            printf("session_windows_token_open_elevated: unsupported on this platform\n");
            return 1;
#endif /* PLATFORM_WINDOWS */
        }
        else
        {
            r = cplat_session_token_open_user(&session_id, &token, &detail);
            if (report("session_token_open_user", r, &detail) != CPLAT_OK)
            {
                return 1;
            }
        }
    }
    else if (strcmp(o->mode, "logon") == 0)
    {
#if defined(PLATFORM_WINDOWS)
        r = cplat_session_windows_token_logon(&session_id, o->user, o->password != NULL ? o->password : "", &token,
                                              &detail);
        if (report("session_windows_token_logon", r, &detail) != CPLAT_OK)
        {
            return 1;
        }
#else
        printf("session_windows_token_logon: unsupported on this platform\n");
        return 1;
#endif /* PLATFORM_WINDOWS */
    }
    else if (strcmp(o->mode, "from-id") == 0)
    {
#if defined(PLATFORM_WINDOWS)
        if (lookup_user_id(o->user, &id) != CPLAT_OK)
        {
            return 1;
        }
        r = cplat_session_windows_token_from_id(&session_id, &id, &token, &detail);
        if (report("session_windows_token_from_id", r, &detail) != CPLAT_OK)
        {
            return 1;
        }
#else
        (void)id;
        printf("session_windows_token_from_id: unsupported on this platform\n");
        return 1;
#endif /* PLATFORM_WINDOWS */
    }
    else if (strcmp(o->mode, "account-logon") == 0)
    {
#if defined(PLATFORM_WINDOWS)
        /* セッション向けでないトークン。cplat_session_process_start() が拒否することを確かめる。 */
        r = cplat_account_token_windows_logon(o->user, o->password != NULL ? o->password : "", &token, &detail);
        if (report("account_token_windows_logon", r, &detail) != CPLAT_OK)
        {
            return 1;
        }
#else
        printf("account_token_windows_logon: unsupported on this platform\n");
        return 1;
#endif /* PLATFORM_WINDOWS */
    }
    else
    {
        printf("unknown mode: %s\n", o->mode);
        return 2;
    }
    print_token_user(token);

    memset(&so, 0, sizeof(so));
    so.session_id = session_id;
    so.flags = o->no_user_env != 0 ? CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT : 0U;
    so.token = token;
    so.desktop = NULL;
    fill_process_options(&so.process, o);

    r = cplat_session_process_start(&so, &child, &stage, &detail);
    report_start("session_process_start", r, stage, &detail);
    r = finish_child(r, child, o);
    cplat_account_token_dispose(token);
    return r;
}

/* 引数列を解析する。args[0] がサブコマンド。 */
static int parse_options(char **args, int count, options *o)
{
    int i;

    memset(o, 0, sizeof(*o));
    o->wait_seconds = WAIT_SECONDS;
    if (count >= 2 && args[1][0] != '-')
    {
        o->mode = args[1];
    }
    for (i = 2; i < count; i++)
    {
        if (strcmp(args[i], "--") == 0)
        {
            o->command = &args[i + 1];
            args[count] = NULL;
            break;
        }
        else if (strcmp(args[i], "--load-env") == 0)
        {
            o->load_env = 1;
        }
        else if (strcmp(args[i], "--no-user-env") == 0)
        {
            o->no_user_env = 1;
        }
        else if (i + 1 < count && strcmp(args[i], "--user") == 0)
        {
            o->user = args[++i];
        }
        else if (i + 1 < count && strcmp(args[i], "--password") == 0)
        {
            o->password = args[++i];
        }
        else if (i + 1 < count && strcmp(args[i], "--session") == 0)
        {
            o->session = args[++i];
        }
        else if (i + 1 < count && strcmp(args[i], "--elevation") == 0)
        {
            o->elevation = args[++i];
        }
        else if (i + 1 < count && strcmp(args[i], "--wait") == 0)
        {
            o->wait_seconds = atoi(args[++i]);
        }
        else if (i + 1 < count && strcmp(args[i], "--stdio") == 0)
        {
            o->stdio_null = strcmp(args[++i], "null") == 0 ? 1 : 0;
        }
        else if (i + 1 < count && strcmp(args[i], "--env") == 0 && o->env_count < MAX_ENV)
        {
            o->env[o->env_count++] = args[++i];
            o->env[o->env_count] = NULL;
        }
        else
        {
            printf("unknown option: %s\n", args[i]);
            return 1;
        }
    }
    return 0;
}

static int dispatch(char **args, int count)
{
    options o;

    if (count < 1)
    {
        return 2;
    }
    if (strcmp(args[0], "whoami") == 0)
    {
        return cmd_whoami(count >= 2 ? args[1] : NULL);
    }
    if (strcmp(args[0], "sessions") == 0)
    {
        return cmd_sessions();
    }
    if ((strcmp(args[0], "start") == 0 || strcmp(args[0], "sstart") == 0) && count >= 2)
    {
        if (parse_options(args, count, &o) != 0 || o.mode == NULL)
        {
            return 2;
        }
        return strcmp(args[0], "start") == 0 ? cmd_start(&o) : cmd_sstart(&o);
    }
    printf("usage: cplatverify whoami [name] | sessions | start <logon|from-id|cred> ... -- cmd | "
           "sstart <open-user|logon|from-id|account-logon> ... -- cmd | service <argsfile> <outfile> | "
           "service-events <outfile>\n");
    return 2;
}

/* ---- サービス モード (Windows の LocalSystem で実行するため) ---- */

typedef struct service_context
{
    const char *args_path;
    const char *out_path;
} service_context;

static const char *service_event_name(cplat_service_event_type type)
{
    switch (type)
    {
    case CPLAT_SERVICE_EVENT_POWER_SUSPEND:
        return "POWER_SUSPEND";
    case CPLAT_SERVICE_EVENT_POWER_RESUME:
        return "POWER_RESUME";
    case CPLAT_SERVICE_EVENT_SESSION_LOGON:
        return "SESSION_LOGON";
    case CPLAT_SERVICE_EVENT_SESSION_LOGOFF:
        return "SESSION_LOGOFF";
    case CPLAT_SERVICE_EVENT_PRESHUTDOWN:
        return "PRESHUTDOWN";
    case CPLAT_SERVICE_EVENT_SESSION_CONNECT:
        return "SESSION_CONNECT";
    case CPLAT_SERVICE_EVENT_SESSION_DISCONNECT:
        return "SESSION_DISCONNECT";
    case CPLAT_SERVICE_EVENT_SESSION_LOCK:
        return "SESSION_LOCK";
    case CPLAT_SERVICE_EVENT_SESSION_UNLOCK:
        return "SESSION_UNLOCK";
    default:
        return "UNKNOWN";
    }
}

/* 受けた OS イベントを 1 行ずつ ASCII で出力ファイルへ追記し、行ごとにフラッシュする。 */
static void service_events_on_event(const cplat_service_event_info *info, void *user_data)
{
    service_context *ctx = (service_context *)user_data;
    char user_text[CPLAT_ACCOUNT_ID_TEXT_SIZE];
    const char *session_text;
    FILE *out;

    if (info == NULL || ctx == NULL || ctx->out_path == NULL)
    {
        return;
    }
    session_text = info->session_id.text[0] != '\0' ? info->session_id.text : "-";
    if (info->user.kind == CPLAT_ACCOUNT_KIND_NONE)
    {
        strcpy(user_text, "-");
    }
    else if (cplat_account_id_to_string(user_text, sizeof(user_text), &info->user) != CPLAT_OK)
    {
        strcpy(user_text, "(to_string_failed)");
    }
    out = fopen(ctx->out_path, "a");
    if (out == NULL)
    {
        return;
    }
    fprintf(out, "service_event: type=%s session=%s user=%s\n", service_event_name(info->type), session_text,
            user_text);
    fflush(out);
    fclose(out);
}

static int service_events_on_run(void *user_data)
{
    (void)user_data;
    while (cplat_service_wait_for_stop(cplat_timespan_infinity()) == CPLAT_ERR_TIMEOUT)
    {
    }
    return 0;
}

static int cmd_service_events(const char *out_path)
{
    static service_context ctx;
    cplat_service_definition def;
    int exit_code = 0;
    int r;
    FILE *out;

    out = fopen(out_path, "a");
    if (out != NULL)
    {
        fclose(out);
    }
    ctx.args_path = NULL;
    ctx.out_path = out_path;
    memset(&def, 0, sizeof(def));
    def.name = "cplatverify-events";
    def.display_name = "cplatverify-events";
    def.on_run = service_events_on_run;
    def.on_event = service_events_on_event;
    def.user_data = &ctx;
    r = cplat_service_run(&def, &exit_code);
    return r == CPLAT_OK ? exit_code : 1;
}

/* 引数ファイル (1 行 1 引数、UTF-8) を読み、サブコマンドを実行して出力ファイルへ書く。 */
static int service_on_run(void *user_data)
{
    service_context *ctx = (service_context *)user_data;
    char *args[MAX_SERVICE_ARGS + 1];
    char line[LINE_SIZE];
    int count = 0;
    int result;
    FILE *in;

    if (freopen(ctx->out_path, "w", stdout) == NULL)
    {
        return 3;
    }
    setvbuf(stdout, NULL, _IONBF, 0);
    in = fopen(ctx->args_path, "r");
    if (in == NULL)
    {
        printf("cannot open args file: %s\n", ctx->args_path);
        return 3;
    }
    while (count < MAX_SERVICE_ARGS && fgets(line, sizeof(line), in) != NULL)
    {
        size_t len = strlen(line);

        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
        {
            line[--len] = '\0';
        }
        if (len == 0)
        {
            continue;
        }
        args[count] = (char *)malloc(len + 1U);
        if (args[count] == NULL)
        {
            break;
        }
        memcpy(args[count], line, len + 1U);
        count++;
    }
    fclose(in);
    args[count] = NULL;
    result = dispatch(args, count);
    printf("service_run: done result=%d\n", result);
    return result;
}

static int cmd_service(const char *args_path, const char *out_path)
{
    static service_context ctx;
    cplat_service_definition def;
    int exit_code = 0;
    int r;

    ctx.args_path = args_path;
    ctx.out_path = out_path;
    memset(&def, 0, sizeof(def));
    def.name = "cplatverify";
    def.display_name = "cplatverify";
    def.on_run = service_on_run;
    def.user_data = &ctx;
    r = cplat_service_run(&def, &exit_code);
    return r == CPLAT_OK ? exit_code : 1;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc >= 4 && strcmp(argv[1], "service") == 0)
    {
        /* スレッドを作る前の、単一スレッドの段階で呼ぶ。 */
        if (cplat_service_prepare_run() != CPLAT_OK)
        {
            return 1;
        }
        return cmd_service(argv[2], argv[3]);
    }
    if (argc >= 3 && strcmp(argv[1], "service-events") == 0)
    {
        /* スレッドを作る前の、単一スレッドの段階で呼ぶ。 */
        if (cplat_service_prepare_run() != CPLAT_OK)
        {
            return 1;
        }
        return cmd_service_events(argv[2]);
    }
    return dispatch(&argv[1], argc - 1);
}
```
