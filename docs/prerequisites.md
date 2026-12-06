# cplat の前提

cplat を組み込むプログラムが満たす環境と、cplat がアプリケーションへ課す制約は、この文書にまとめます。

機能ごとの前提は、この文書の該当する節へ追記します。  
対応する OS の最小の版は、機能ごとに併記します。

## 前提とする環境

### 対応する OS と最小の版

cplat は Linux と Windows で動作します。  
Windows の機能ごとの最小の版は、次の表のとおりです。  
Linux の前提は、次の節の C ランタイムとライブラリです。

Table: Windows の機能ごとの対応する最小の版

| 機能 | 最小の版 | 根拠 |
|---|---|---|
| コンソールの UTF-8 の扱い | Windows 10 1903 以降 | アプリケーション マニフェストの `activeCodePage=UTF-8` を使います。説明は [Windows における UTF-8 対応](../../../framework/makefw/docs/windows-utf8-console.md) です。 |
| 子孫の管理 | Windows 10 と Windows Server 2016 以降 | 起動時の属性リストでジョブを指定します (`PROC_THREAD_ATTRIBUTE_JOB_LIST`)。根拠は [UpdateProcThreadAttribute](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-updateprocthreadattribute) です。 |

子孫の管理とは、起動した子プロセスを、Linux では新しいプロセス グループの先頭にし、Windows ではジョブへ入れて起動することです。  
`cplat_process_run_shell_sync()` は、呼び出し側の指定にかかわらず子孫の管理を有効にします。

### C ランタイムとライブラリ

cplat は glibc 2.28 でも動作します。  
スレッド識別子の取得 (`cplat_process_get_tid()`)、`pidfd_open`、デッド ライン スケジューリングなどの一部の呼び出しは、glibc 2.28 にラッパー関数がないためシステム コールで呼び出します。  
根拠は `prod/libsrc/cplat/runtime/process.c` の `cplat_process_get_tid()` と `SYS_pidfd_open` のコメント、および `prod/libsrc/cplat/runtime/process_priority_linux.c` のファイル先頭のコメントです。

Linux のサービス機能をビルドするには、systemd の開発パッケージが必要です。  
パッケージ名とリンクの方法は [リンク方式の規約](link-policy.md) に記載しています。

### 確認していない環境

この節の Windows の版の前提について、実機で確認したのは Windows 11 だけであり、それ以外の版での実機確認は行っていません。

## アプリケーションへの制約

### シグナル ハンドラー

#### 設置する条件

cplat は、次のいずれかを初めて呼び出した時点で、終了処理のシグナル ハンドラーが未設置であれば設置します。

- `cplat_shutdown_register()`
- `cplat_shutdown_request_register()`
- 子孫の管理を有効にした `cplat_process_run_sync()`
- `cplat_process_run_shell_sync()`

設置するのは、Linux の `SIGINT` と `SIGTERM` のハンドラーと、Windows のコンソール制御ハンドラーです。  
設置は 1 回だけで、プロセスが終了するまで残します。

#### アプリケーション独自のハンドラー

Linux では `signal()` で設置するため、先にアプリケーションが設置していた `SIGINT` と `SIGTERM` のハンドラーは置き換わります。  
cplat の設置の後にアプリケーションが同じシグナルのハンドラーを設置し直すと、cplat の終了処理と終了要求の中継は実行されません。

#### 終了要求を受けた後の動作

終了要求とは、Linux の `SIGINT` と `SIGTERM`、および Windows のコンソール制御イベントです。  
終了要求コールバックとは、`cplat_shutdown_request_register()` で登録する処理です。  
中継の対象とは、子孫の管理を有効にした `cplat_process_run_sync()` と、`cplat_process_run_shell_sync()` の待機中です。  
既存の手順とは、終了時の後処理を実行したあと、Linux ではシグナルの扱いを既定に戻して同じシグナルを再送出し、Windows では OS の既定の処理で終了することです。

終了の依頼から強制終了までの時間を、猶予時間と呼びます。  
猶予時間が 0 の場合は、終了を依頼せずに強制終了します。

Table: 終了要求を受けた後の親の扱い

| 親の状態 | 親の扱い |
|---|---|
| 終了要求コールバックを登録している | 登録したコールバックが呼び出され、親のプロセスは実行を続けます。待機中の同期の実行は、子プロセスの終了を見届けてから呼び出し元へ戻ります。 |
| 登録していない。中継の対象の同期の実行が待機中である | 親の終了を保留します。待機中の同期の実行が子プロセスの終了を見届けた後、保留した終了要求を既存の手順で処理し、親のプロセスが終了します。 |
| 登録していない。中継の対象の同期の実行が待機中でない | 既存の手順で親のプロセスが終了します。 |

保留は、中継の対象の同期の実行が 1 つでも待機中である間続きます。  
複数のスレッドが待機中の場合は、すべての子プロセスの終了を見届けた後に親のプロセスが終了します。  
親の終了の遅れは、待機中の実行のうち最も長い「猶予時間 + `CPLAT_PROCESS_TERMINATE_WAIT_MS` (3000 [ms])」の範囲です。  
cplat は、2 回目以降の終了要求を受けても、保留している時間を短くしません。

最後に子プロセスの終了を見届けた同期の実行は、親のプロセスが終了するまで呼び出し元へ戻りません。  
それより先に子プロセスの終了を見届けた同期の実行は、呼び出し元へ戻ります。  
この扱いは Linux と Windows で一致します。

Linux では、終了処理のシグナル ハンドラーは保留したシグナルの番号を記録し、中継の通知を行って戻ります。  
終了時の後処理と、同じシグナルの再送出は、最後に子プロセスの終了を見届けた同期の実行が、呼び出したスレッドの通常の文脈で行います。

Windows の `CTRL_C_EVENT` と `CTRL_BREAK_EVENT` には、ハンドラーから戻るまでの時間の上限がありません ([HandlerRoutine](https://learn.microsoft.com/en-us/windows/console/handlerroutine))。  
コンソール制御ハンドラーは、待機中の同期の実行がすべて子プロセスの終了を見届けるまで待ってから、既存の手順を続けます。

Windows の `CTRL_CLOSE_EVENT`、`CTRL_LOGOFF_EVENT`、`CTRL_SHUTDOWN_EVENT` には、ハンドラーから戻るまでの時間に OS の上限があり、上限を過ぎると OS が親のプロセスを終了させます。  
これらのイベントでは、保留の前に、待機中の実行ごとに次の式を満たすかを判定します。

猶予時間 + `CPLAT_PROCESS_TERMINATE_WAIT_MS` ≦ 取得した上限 - 1000 [ms]

満たす実行は、`CTRL_C_EVENT` と同じく、猶予時間に従った終了の後に子プロセスの終了を見届けます。  
満たさない実行は、終了の依頼と猶予なしで、ジョブを直ちに強制終了します。  
上限の取得に失敗した場合は、すべての実行を満たさないものとして扱い、直ちに強制終了します。  
直ちに強制終了した実行の回収は、ハンドラーでは待ちません。  
その実行は、回収の後、親のプロセスが終了するより先であれば呼び出し元へ戻り、戻る前に親のプロセスが終了すれば、その実行も終了します。  
呼び出し元へ戻らないのは、時間の上限に収まりハンドラーが待つ実行のうち、最後に子プロセスの終了を見届けた実行だけです。  
親の終了の遅れは、満たす実行の中で最も長い「猶予時間 + 回収の上限」であり、取得した上限から 1000 [ms] を差し引いた時間に収まります。

Table: 時間の上限があるコンソール制御イベントと、取得する上限

| イベント | 取得する上限 | 既定の上限 |
|---|---|---|
| `CTRL_CLOSE_EVENT` | 応答のないアプリケーションが終了するまでの時間 (`SPI_GETHUNGAPPTIMEOUT`) | 5000 [ms] |
| `CTRL_LOGOFF_EVENT` | ログオフ時にプロセスの終了を待つ時間 (`SPI_GETWAITTOKILLTIMEOUT`) | 5000 [ms] |
| `CTRL_SHUTDOWN_EVENT` | `cplat_service_run()` がサービス制御マネージャーへの接続に成功しているプロセスは、サービスの終了を待つ時間 (`SPI_GETWAITTOKILLSERVICETIMEOUT`)。それ以外は、プロセスの終了を待つ時間 (`SPI_GETWAITTOKILLTIMEOUT`) | サービスのプロセスは 20000 [ms]。それ以外は 5000 [ms] |

終了要求コールバックを登録していない親が終了要求を受けてから、親のプロセスが終了するまでの間に、ほかのスレッドが中継の対象の同期の実行を新しく呼び出した場合は、子プロセスを起動せずに `CPLAT_ERR_CANCELED` を返します。  
この間には、保留の間と、時間の上限があるイベントで直ちに強制終了してから既存の手順へ進む間の両方を含みます。  
保留の時間は長くなりません。  
中継の対象でない同期の実行と `cplat_process_start()` は、この間も既存の動作のままです。  
終了要求コールバックを登録している親は終了を保留しないため、新しい実行も通常どおり起動します。

#### system 関数が行うシグナルの設定

子プロセスの実行中に、C 標準ライブラリの `system()` が待機中に行う `SIGINT` と `SIGQUIT` の無視、および `SIGCHLD` のブロックは行いません。

#### 終了処理以外でシグナルを扱う箇所

Table: 終了処理以外で cplat がシグナルを扱う箇所

| 箇所 | 扱い |
|---|---|
| 対話的プロンプト (`prod/libsrc/cplat/prompt/prompt_linux.c`) | 入力の間だけ `SIGWINCH` のハンドラーを `sigaction()` で設置し、入力が終わると以前のハンドラーへ戻します。 |
| サービス (`prod/libsrc/cplat/service/service_linux.c` の `cplat_internal_service_os_prepare_run()`) | Linux で `pthread_sigmask()` により `SIGHUP` をブロックします。ブロックはプロセスの終了まで戻さず、`fork()` と `execve()` を越えて子プロセスへ引き継がれます。 |
