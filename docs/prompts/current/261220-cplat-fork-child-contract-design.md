<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-20 17:28:19 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-fork-child-contract-overview.md`、`261220-cplat-fork-child-contract-discussion.md`、`261220-cplat-fork-child-contract-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261220 cplat の fork 子契約と残課題 最終仕様

cplat の終了処理の状態 (コールバックの登録、専用のスレッド、中継) は、実行ファイルを読み込んで始まったプロセスに属し、子プロセスへ引き継ぎません。  
本仕様は、`exec` しない `fork()` の子で終了処理を働かせない契約、testfw の死亡テストの起動方式の統一、`processTest` と `shutdownTest` の再構成、`porter` の `tcpServer` の修正、`account-session` の手動検証手順の自己完結化、および `how-to-mock.md` への前提の追記を確定します。  
あわせて、`261212-cplat-defect-suspects-backlog.md` の BL-001 から BL-004 までの扱いを整理します。

## 子プロセスへ終了処理の状態を引き継がない契約

### 契約の要点と OS 間の対称性

両 OS に共通する公開の契約として、`app/cplat/docs/prerequisites.md` に次の前提を置きます。

- 終了処理の登録、専用のスレッド、中継の状態は、実行ファイルを読み込んで始まったプロセスに属し、子プロセスへ引き継ぎません。
- Windows の子プロセスは OS の性質により常に白紙で始まります。Linux の `exec` へ進む子プロセス (`cplat_process_start()` など) も同様です。
- Linux で `exec` せずに `fork()` した子プロセス (親が終了処理を準備した後に `fork()` した子) では、cplat の終了処理は働きません。
    - 終了のシグナルを受けると、コールバックを呼ばずにシグナルの扱いを既定に戻して再送出し、既定の動作で終了します。
    - `exit()` または `cplat_exit()` で終了しても、親が登録した終了コールバックと内部の後始末を呼ばず、終了処理のロックにも触れません。
    - `cplat_shutdown_register()`、`cplat_shutdown_request_register()`、および中継の対象の同期の実行 (子孫の管理を有効にした `cplat_process_run_sync()` と `cplat_process_run_shell_sync()`) は、ロックと `cplat_call_once()` に触れずに `CPLAT_ERR_UNSUPPORTED` を返します。中継の対象の同期の実行は子プロセスを起動しません。
- `exec` しない `fork()` の子で終了処理以外の cplat の関数を使用してよい範囲は、POSIX の `fork()` の規則に従います。`fork()` の時点でマルチスレッドだった子は、`exec` または `_exit()` まで async-signal-safe な操作だけを行えます。cplat の終了処理を準備した親は専用のスレッドを持つため常にマルチスレッドであり、終了処理自体は `fork()` 時点のスレッドの数に関係なく子では働きません。

> [!IMPORTANT]
> 子プロセスであることを検出できるのは、親が終了処理を準備して `pthread_atfork()` の子のハンドラーを登録した後の `fork()` です。  
> 準備していない親の子には cplat の終了処理の状態がないため、引き継ぐ対象もありません。

### shutdown.c の実装変更と削除する関数

`app/cplat/prod/libsrc/cplat/runtime/shutdown.c` を次のとおり変更します。`pthread_atfork()` の準備ハンドラーと親のハンドラー、およびロックの再初期化は追加しません。

1. **子プロセスである印の追加**:
    - `#if defined(PLATFORM_LINUX)` に、`static cplat_atomic_i32 s_forked_child = CPLAT_ATOMIC_INIT(0);` を追加します。
    - 子の状態を参照する補助関数 `shutdown_in_forked_child()` を追加します。Linux では `cplat_atomic_load_i32(&s_forked_child, CPLAT_MEMORY_ORDER_ACQUIRE) != 0` を返し、Windows では常に `0` を返します。
    - `shutdown_atfork_child()` の先頭側で `cplat_atomic_store_i32(&s_forked_child, 1, CPLAT_MEMORY_ORDER_SEQ_CST);` を実行します。既存の `s_signal_ready` のクリアと `s_signal_fd` / `s_relay_doorbell` の `close()` は維持します。いずれも async-signal-safe な操作だけです。
2. **子の `exit()` の経路の遮断**:
    - `shutdown_atexit_callback()` の先頭で `shutdown_in_forked_child()` を確認し、真であれば `invoke_shutdown_callbacks_once()` と `invoke_internal_cleanup()` を呼ばずにそのまま戻ります。
3. **子での登録と中継開始の拒否**:
    - `cplat_shutdown_register()` と `cplat_shutdown_request_register()` では、NULL 引数の検査の直後、`prepare_shutdown()` の前に `shutdown_in_forked_child()` を確認し、真であれば `CPLAT_ERR_UNSUPPORTED` を返します。
    - `cplat_internal_shutdown_relay_begin()` では、NULL 引数の検査の直後、`prepare_shutdown()` の前に `shutdown_in_forked_child()` を確認し、真であれば `CPLAT_ERR_UNSUPPORTED` を返します。
    - 内部の後始末を登録する `cplat_internal_cleanup_register()` でも、NULL 引数の検査の直後、`prepare_shutdown()` と `shutdown_lock()` の前に `shutdown_in_forked_child()` を確認し、真であれば `CPLAT_ERR_UNSUPPORTED` を返します。子で登録しても、子の `exit()` では内部の後始末を呼ばないため、成功として扱わずに拒否します。
    - `cplat_internal_cleanup_register()` の呼び出し元は変更しません。`app/cplat/prod/libsrc/cplat/argparser/argparser.c` の既定パーサーの初期化は、登録の失敗時に既定パーサー用のロックを破棄して `NULL` とする既存の経路で扱います。そのため、親が既定パーサーを初期化する前に `fork()` した子では、既定パーサーを使えません。`app/cplat/prod/libsrc/cplat/runtime/elevated_process.c` の呼び出しは Windows の区間にあるため、影響しません。
    - `app/cplat/prod/libsrc/cplat/runtime/process.c` の呼び出し元は、`cplat_internal_shutdown_relay_begin()` の戻り値が `CPLAT_OK` 以外ならそのまま返して子プロセスを起動しないため、`process.c` の本体は変更不要です。
4. **専用スレッドと通知資源の作り直しの削除**:
    - `ensure_signal_worker()` の前方宣言と定義を削除します。
    - `cplat_shutdown_register()`、`cplat_shutdown_request_register()`、`cplat_internal_shutdown_relay_begin()` にある `ensure_signal_worker()` の呼び出し 3 か所を削除します。
    - `cplat_internal_shutdown_relay_begin()` にある、ロック取得後の `relay_open_doorbell()` の作り直しの呼び出しを削除します。`relay_open_doorbell()` 自体は `init_relay()` から初回作成時に呼ばれるため残し、作り直しの記述を含むコメントを初回作成のみの説明へ更新します。
    - `s_signal_worker_once`、`s_signal_ready`、`start_signal_worker()` などのコメントから、子での作り直しに関する記述を削除します。

### shutdown.h と関連ヘッダーの契約変更

- `app/cplat/prod/include/cplat/runtime/shutdown.h`:
    - `cplat_shutdown_register()` の Doxygen コメントにある「子で登録し直すか中継の対象を呼ぶと専用のスレッドと通知の資源を作り直す」記述を削除し、終了処理の登録がプロセスに属し子プロセスへ引き継がないこと、Linux で `exec` せずに `fork()` した子では親のコールバックを呼ばず `@ref CPLAT_ERR_UNSUPPORTED` を返すことへ書き換えます。
    - `cplat_shutdown_register()` と `cplat_shutdown_request_register()` の `@return` に `@ref CPLAT_ERR_UNSUPPORTED` を追加します。
    - `cplat_shutdown_request_register()` の本文で `cplat_shutdown_register()` の子の扱いを参照している箇所はそのまま維持できます。
- `app/cplat/prod/include/cplat/runtime/process.h`:
    - `cplat_process_run_sync()` の `@return` に、子孫の管理を有効にした実行を Linux で `exec` しない `fork()` の子から呼び出した場合は子プロセスを起動せずに `@ref CPLAT_ERR_UNSUPPORTED` を返す旨を追加します。
    - `cplat_process_run_shell_sync()` の `@retval` に `CPLAT_ERR_UNSUPPORTED` (同上の条件) を追加します。
- `app/cplat/prod/include_internal/cplat/runtime/shutdown_relay.h`:
    - `cplat_internal_shutdown_relay_begin()` の Doxygen コメントに、Linux で `exec` せずに `fork()` した子では `@ref CPLAT_ERR_UNSUPPORTED` を返す旨を追記します。
- `app/cplat/prod/include_internal/cplat/runtime/shutdown_internal.h`:
    - `cplat_internal_cleanup_register()` の `@retval` に、`CPLAT_ERR_UNSUPPORTED` (Linux で `exec` せずに `fork()` した子から呼び出した場合。登録せず、終了処理のロックにも触れない) を追加します。

公開関数の追加・削除・名称変更・シグネチャ変更はないため、`exportTest.cc` と `mock_cplat` の変更は不要です。

### 契約と逆引きの同期対象文書

- `app/cplat/docs/prerequisites.md`: 「fork した子プロセス」の節を、上記の契約 (終了処理を引き継がないこと、シグナル・`exit()`・登録・中継の振る舞い、POSIX の `fork()` の規則に従うこと) に書き換えます。
- `app/cplat/docs/functional-spec/runtime.md`: 「前提と制約」に、終了処理の状態は実行ファイルを読み込んで始まったプロセスに属し子プロセスへ引き継がないこと、Linux で `exec` せずに `fork()` した子では終了処理が働かないこと、および終了処理以外の利用範囲は OS の `fork` の規則に従うことを追記します (機能仕様の規範に従い、関数名や結果コード名は記載しません)。
- `app/cplat/docs/api-cheatsheet.md`: `cplat_process_run_sync` / `cplat_process_run_shell_sync` の説明と、「プロセス終了時の共通フック」節に、Linux で `exec` しない `fork()` の子では登録と中継の対象の実行が `CPLAT_ERR_UNSUPPORTED` を返すこと、および `exit()` / `cplat_exit()` で親のコールバックを呼ばないことを追記します。

## 死亡テストを両 OS で再起動方式にそろえる構成

### testfw の 2 つの main の変更

Linux の既定の死亡テスト方式 `fast` は `exec` しない `fork()` で子を作るため、親で終了処理を準備した後の死亡テストの子では新しい契約により終了処理が働かなくなります。  
両 OS で死亡テストの子を「テストの実行ファイルを起動し直した新しいプロセス」にそろえるため、`framework/testfw` の 2 つの main を変更します。

- `framework/testfw/libsrc/testfw_gtest_main/testfw_gtest_main.cc` (`main()`)
- `framework/testfw/libsrc/gtest_wrapmain/gtest_wrapmain.cc` (`__wrap_main()`)

両ファイルで、既定の `death_test_style` を `"threadsafe"` に設定します。  
明示の指定を優先させるため、`InitGoogleTest(&argc, argv)` の前で、環境変数 `GTEST_DEATH_TEST_STYLE` が未設定の場合だけ `GTEST_FLAG_SET(death_test_style, "threadsafe");` を呼びます。  
コマンド ラインの `--gtest_death_test_style` は、続く `InitGoogleTest()` の解析で上書きされます。環境変数は、gtest がフラグの既定値として読み込むため、設定されている場合は変更しません。  
`framework/testfw/docs/how-to-test.md` に、死亡テストの子がテスト本体を最初から実行し直すため、死亡の文より前の Arrange が親と子の両方で実行されることを追記します。

### 死亡テストの子プロセスの起動方式の根拠

リポジトリの `framework/testfw/gtest/` (`TARGET_GTEST_VERSION` は `1.17.0`) は、ヘッダーとビルド済みのライブラリだけを持ちます。  
OS ごとの死亡テストの方式は、次の記載とライブラリの内容で確かめられます。

Table: framework/testfw/gtest の死亡テストの方式の根拠

| ファイル | 箇所 | 内容 |
|---|---|---|
| `include/gtest/gtest-death-test.h` | 45–50 行 | `"threadsafe"` は子プロセスがテストの実行ファイルを先頭から実行し直す方式、`"fast"` は `fork()` の直後にテストの文を実行する方式 |
| `include/gtest/internal/gtest-port.h` | 102–106 行、853–855 行 | `GTEST_DEFAULT_DEATH_TEST_STYLE` の既定は `"fast"` で、推奨は `"threadsafe"` |
| `lib/linux_el9_x64/libgtest.a` | シンボル | `ExecDeathTest::AssumeRole()` (`threadsafe`) と `NoExecDeathTest::AssumeRole()` (`fast`) の 2 つの実装を持つ |
| `lib/windows_x64/md/gtest.lib` | シンボルと文字列 | 死亡テストの実装は `WindowsDeathTest` だけで、`ExecDeathTest` と `NoExecDeathTest` を持たない。`GetModuleFileNameA(nullptr, executable_path, ...)` で得た自身の実行ファイルを `CreateProcessA()` で起動する |

Windows の死亡テストは、`death_test_style` の値に関係なく、常にテストの実行ファイルを起動し直します。  
このため、`"threadsafe"` の設定は Linux の死亡テストだけの振る舞いを変え、両 OS の死亡テストの子がともに起動し直したプロセスになります。

### Linux の死亡テストを持つ全ディレクトリと threadsafe 化の影響

`app/` および `framework/` の全ソース (`gtest`、`prod`、`bin_test`、`docs`、ビルド生成物を除く) を `EXPECT_DEATH`、`EXPECT_EXIT`、`ASSERT_DEATH`、`ASSERT_EXIT`、`EXPECT_DEBUG_DEATH`、`ASSERT_DEBUG_DEATH`、`EXPECT_DEATH_IF_SUPPORTED`、`ASSERT_DEATH_IF_SUPPORTED` で検索したところ、12 ファイル (11 ディレクトリ) が該当しました。  
`framework/` 配下に死亡テストを持つテスト ディレクトリはありません。

`threadsafe` 方式では、死亡テストの子プロセスが `main()` からテスト本体を最初から実行し直します。  
したがって、死亡の文より前の準備 (Arrange) が親と子の両方で実行される点に注目し、各ディレクトリへの影響を判定しました。

Table: 死亡テストを持つ全ディレクトリと threadsafe 化の影響

| ディレクトリ (対象ファイル) | 実行 OS | 死亡の文の前の準備の内容 | Linux での影響 |
|---|---|---|---|
| `app/cplat/test/src/libcplatTest/crt/unistdTest` (`unistdFdTest.cc`) | Linux / Windows (一部 Linux 限定) | 準備なし (Arrange が空) | なし |
| `app/cplat/test/src/libcplatTest/runtime/abortTest` (`abortTest.cc`) | Linux / Windows | 準備なし (Arrange が空、9 件すべて) | なし |
| `app/cplat/test/src/libcplatTest/runtime/processTest` (`processTest.cc`) | Linux / Windows | `EXPECT_EXIT` の 4 件のうち、`managed_run_sync_defers_parent_termination_until_children_end` は親と子で別の一時ディレクトリを作る | **あり**。ただし自己再起動の役へ移行して `EXPECT_EXIT` の 4 件を廃止するため解消する |
| `app/cplat/test/src/libcplatTest/runtime/shutdownTest` (`shutdownTest.cc`) | Linux (該当テストは `PLATFORM_LINUX`) | `SetUp()` による状態リセットと `AllowLeak(&mock_stdlib_)`、`atexit` の実体委譲の設定 (8 テスト) | なし (子でも `SetUp()` と Arrange を独立に再実行して同じ状態を得る。外部の共有資源を作らない) |
| `app/cplat/test/src/libcplatTest/runtime/stackLimitTest` (`stackLimitTest.cc`) | Linux | `has_room_to_raise()` の確認だけ (`RLIMIT_STACK` の判定) | なし |
| `app/cplat/test/src/libcplatTest/service/serviceLinuxEventsTest` (`serviceLinuxRunTest.cc`) | Linux | `make_run_def()` と `mock_cplat_` の `ON_CALL` 設定のみ (1 件) | なし |
| `app/cplat/test/src/libcplatTest/sync/syncTest` (`syncAdditionalFailureTest.cc`、`syncFailureInjectionTest.cc`) | Linux | `cplat_condvar_create()` / `cplat_local_lock_create()` / `cplat_local_rwlock_create()` と mock の設定のみ | なし (プロセス内の独立した同期資源のみ) |
| `app/porter/test/src/cmd/linux/tcpServerLinuxTest` (`tcpServerLinuxTest.cc`) | Linux | `mock_unistd` の `AllowLeak`、`socket()` / `bind(sin_port = 0)` / `listen()` / `connect()` / `send()` のループバック接続対の作成 (1 件) | なし (ポート 0 のエフェメラル ポートで親と子が別々のソケット対を作るため競合しない) |
| `app/cplat/test/src/libcplatTest/crypto/cryptoTest` (`cryptoWindowsAbortTest.cc`) | Windows のみ (`#if defined(PLATFORM_WINDOWS)`) | — | 対象外 (Linux でコンパイルされない) |
| `app/cplat/test/src/libcplatTest/crypto/hkdfTest` (`hkdfTest.cc`) | 死亡テストは Windows のみ (`#ifdef _WIN32`) | — | 対象外 (Linux では死亡テストなし) |
| `app/porter/test/src/cmd/windows/tcpServerWindowsTest` (`tcpServerWindowsTest.cc`) | Windows のみ | — | 対象外 (Linux でコンパイルされない) |

### processTest の中継の 4 シナリオの共通化

`app/cplat/test/src/libcplatTest/runtime/processTest/processTest.cc` では、中継の 4 シナリオ (終了要求の中継、中継しない実行、親の終了の保留、保留の間の取り消し) が、Linux (`EXPECT_EXIT` と `scenario_*`) と Windows (`--cplat-process-test-role=` の自己再起動と `windows_role_*`) に二重に実装されています。  
これを両 OS 共通の役の表 (`parent-relay`、`parent-plain`、`parent-deferred`、`parent-canceled` と必要な `child-*` の役) と共通の役の本体へ統合し、Linux の `EXPECT_EXIT` の 4 テスト (`managed_run_sync_relays_shutdown_request_and_parent_continues`、`plain_run_sync_does_not_relay_shutdown_request`、`managed_run_sync_defers_parent_termination_until_children_end`、`managed_run_sync_returns_canceled_while_parent_termination_is_pending`) を廃止します。

OS ごとに分けるのは、次の 2 点だけです。

1. **終了要求の送り方**: Linux は `kill(getpid(), SIGTERM)`、Windows は `GenerateConsoleCtrlEvent()`。
2. **補助の親プロセスの起動**: Linux は `cplat_process_start()` で自プロセスを起動し直す処理、Windows は新しいコンソールと新しいプロセス グループで起動する現行の処理。

この変更により、`managed_run_sync_returns_canceled_while_parent_termination_is_pending` (BL-003) も自己再起動した新しいプロセスで動くようになり、「子プロセスで登録し直しているか」という前提そのものがなくなります。

役の振り分けは、現行の Windows と同じく静的な初期化の段階で、`main()` より前に行います。  
起動時のコマンド ライン引数は、Linux では `/proc/self/cmdline` (NUL 区切りの引数の並び) から、Windows では現行どおり `__argc` と `__argv` から読みます。  
先頭の引数が `--cplat-process-test-role=<役の名前>` の場合だけ役の表から本体を選んで実行し、その終了コードでプロセスを終えます。該当しない場合は何もせず、通常の gtest の実行へ進みます。  
Linux の読み取り箇所には、根拠として `see: https://man7.org/linux/man-pages/man5/proc_pid_cmdline.5.html` を残します。

### shutdownTest の fork テストの置き換え

`app/cplat/test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc` にある Linux 専用の `fork()` テスト 4 件を、新しい契約に合わせた 3 件へ再構成します。

- **維持 (1 件)**: `test_forked_child_terminates_by_default_without_reregistration` (親で終了要求コールバックを登録した後の子が `SIGTERM` を受けると、コールバックを呼ばずに既定の動作で終了する)。
- **削除 (3 件)**: 専用スレッドと通知資源の作り直しを前提とする次の 3 テストと、これらだけが使う補助関数を削除します。
    - `test_forked_child_recreates_worker_on_reregistration` (`child_reregisters_and_receives_signal`)
    - `test_forked_child_reregistration_fails_when_worker_creation_fails` (`child_reregistration_fails`)
    - `test_forked_child_defers_signal_while_relay_waiter_without_reregistration` (`child_relays_signal_without_reregistration`)
- **追加 (2 件、上記 3 件の置き換え)**:
    1. 子で `cplat_shutdown_register()`、`cplat_shutdown_request_register()`、`cplat_internal_shutdown_relay_begin()`、`cplat_internal_cleanup_register()` がいずれも `CPLAT_ERR_UNSUPPORTED` を返すこと。さらに、親の別スレッドが終了処理のロックを保持した状態で `fork()` しても、子が止まらずにこれらの呼び出しから `CPLAT_ERR_UNSUPPORTED` で戻ること (BL-002 の確認)。
    2. 子が `exit()` で終了しても、親が登録した終了コールバックと内部の後始末が呼ばれないこと。

## 利用する app の結合を契約に合わせる変更

`app/porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c` は、cplat を使うプロセスで `exec` しない `fork()` を行う見本コードです。  
現行コードは、親が登録した終了コールバックを子が継承して実行してしまうという誤った理由コメントのもとで、子の終了に生の `exit(0)` を呼んでいます。  
新しい契約では、子で `cplat_exit()` を呼んでも親が登録した終了処理は呼ばれないため、Linux 版と Windows 版および親と子の書き方をそろえます。

- `run_fork_server()` の子プロセスの分岐にある `exit(0)` を `cplat_exit(0)` に変更し、直前のコメントを新しい契約 (`exec` しない `fork()` の子では cplat は親が登録した終了処理を呼ばず、`prerequisites.md` に従う旨) に書き換えます。
- `worker_loop()` の直前のコメント (同じ誤った理由を記載している箇所) を新しい契約の記述に書き換えます。`worker_loop()` は `fork()` した子からだけ呼ばれるため、末尾の `exit(0)` を `cplat_exit(0)` に、`epoll_create1()` と `epoll_ctl()` の失敗時の `exit(1)` を `cplat_exit(1)` に変更します。
- 変更後の `tcpServer_linux.c` に、子プロセスを終える生の `exit()` は残りません。

## account-session の手動検証を cplat 単独で完結させる変更

BL-001 を解消し、`app/cplat/docs/account-session-manual-verification.md` から個別 app (`service-sample`) への参照をすべて取り除きます。  
付録の検証用プログラム `cplatverify` に、サービスの OS イベントを出力するサブコマンド (`service-events`) を追加し、M1 から M9 までを `cplatverify` の 1 本で完結させます。

- **付録の `cplatverify`**:
    - `service-events <出力ファイル>` サブコマンドを追加します。`cplat_service_definition` の `on_event` にイベントを書くコールバックを、`on_run` に `cplat_service_wait_for_stop()` で停止の要求まで待つ処理を設定し、`cplat_service_run()` を呼びます。
    - コールバックでは、1 イベントを 1 行として、イベント種別 (`CPLAT_SERVICE_EVENT_` を除いた名前、例: `SESSION_LOGON`)、セッション識別子、ユーザーが判明する場合は `cplat_account_id_to_string()` の文字列を、ASCII で出力ファイルへ追記し、行ごとにフラッシュします (既存の `cplatverify` の「出力は ASCII のみ」の方針に合わせます)。
    - 行の形は `service_event: type=<種別> session=<セッション識別子> user=<ユーザーの識別子>` とし、ユーザーが不明な場合は `user=-` とします。
- **本文の `service-sample` 参照の解消**:
    - 検証項目の表 (M9 行) から `service-sample` の表記を外し、`cplatverify` に統一します。
    - 「ビルド」節のサブコマンド表に `service-events` を追加します。
    - Windows のビルド節にある DLL の複製元 (`$Repo\app\service-sample\prod\cbin\*.dll`) を、各 app の `prod\lib` に改めます。makefw は Windows の DLL をインポート ライブラリと同じ出力先へ置き、各 app の README も同じ配置を示します。`dir` の確認と `copy` の対象は次の 5 つです。
        - `$Repo\app\cplat\prod\lib\libcplat.dll`
        - `$Repo\app\cjson\prod\lib\libcjson_app.dll`
        - `$Repo\app\zlib\prod\lib\libzlib_app.dll`
        - `$Repo\app\openssl\prod\lib\libcrypto-3-x64_app.dll`
        - `$Repo\app\openssl\prod\lib\libssl-3-x64_app.dll`
    - M9 の本文から `service-sample` の README へのリンク、実行ファイル、ログ、実装ファイルへの言及を除き、`cplatverify service-events <出力ファイル>` の手順に置き換えます。
        - Windows: 「検証用のサービスの登録 (Windows)」の形に従い、`binPath` を `C:\cplatverify\cplatverify.exe service-events C:\cplatverify\events.txt` とした別のサービス `cplatverify-events` を登録して起動し、`Get-Content C:\cplatverify\events.txt -Wait -Tail 20` で監視します。既存のサービス `cplatverify` は `service` サブコマンドの起動引数で登録済みのため、M9 では使いません。
        - Linux: 「root のサービスとしての実行 (Linux)」の形に従い、`systemd-run` で `"$WORK/cplatverify" service-events "$WORK/events.txt"` を一時的なサービスとして起動し、`tail -F "$WORK/events.txt"` で監視します。操作の後に、そのユニットを `systemctl stop` で止めます。
        - 期待する表示と合否の判定は、日本語のログの文言の代わりに、上記の行の `type`、`session`、`user` の値で記述します。
    - 後始末節の `service-sample` の削除手順とログの削除の記述を、Windows ではサービス `cplatverify-events` の停止と削除に置き換えます。出力ファイルは、既存の一時ディレクトリの削除で消えます。

## BL-004 の状態更新と mock の寿命の前提の文書化

スレッド実行中の mock の破棄の競合 (BL-004) は、`261217-testfw-mock-teardown-race` が `framework/testfw/include/mock_instance.h` に呼び出し口のガードと登録解除時の最大 10 秒の待機を導入したことで対策済みです。  
本案件では残りの 12 ファイルの個別精査は行わず、対策元 `261212-cplat-defect-suspects-backlog.md` の BL-004 の状態更新だけを行います (同案件の CI 確認と第 3 ゲートが未完了である旨を状態の補足に記載します)。

あわせて、`framework/testfw/docs/how-to-mock.md` の「呼び出し口のガードと破棄の待ち」節に、ガードの設計が置いている次の前提の 2 点だけを追記します。  
設計の目的に反する「スレッドが動いている間は mock を生成も破棄もしない」という一律の禁止規則は書きません。

- mock の生成と破棄は、テストの本体のスレッドで行います。
- 失敗の注入 (`WillOnce` などで返す値を変える設定) を別のスレッドが消費するテストでは、そのスレッドを止めてから注入を変えます。

## 変更対象ファイルと変更内容の一覧

Table: リポジトリごとの変更対象

| リポジトリ (サブモジュール) | 変更するファイル |
|---|---|
| `app/cplat` | `prod/libsrc/cplat/runtime/shutdown.c`、`prod/include/cplat/runtime/shutdown.h`、`prod/include/cplat/runtime/process.h`、`prod/include_internal/cplat/runtime/shutdown_relay.h`、`prod/include_internal/cplat/runtime/shutdown_internal.h`、`docs/prerequisites.md`、`docs/functional-spec/runtime.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md`、`test/src/libcplatTest/runtime/processTest/processTest.cc`、`test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc`、`docs/prompts/current/261212-cplat-defect-suspects-backlog.md` |
| `framework/testfw` | `libsrc/testfw_gtest_main/testfw_gtest_main.cc`、`libsrc/gtest_wrapmain/gtest_wrapmain.cc`、`docs/how-to-test.md`、`docs/how-to-mock.md` |
| `app/porter` | `prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c` |

ルートのリポジトリでは、案件の文書のほかに変更するファイルはありません。

Table: 本案件で変更するファイルと変更内容

| ファイル | 変更内容 |
|---|---|
| `app/cplat/prod/libsrc/cplat/runtime/shutdown.c` | `s_forked_child` と `shutdown_in_forked_child()` の追加、`shutdown_atfork_child()` での印の設定、`shutdown_atexit_callback()` での早期 return、登録 2 関数、`cplat_internal_shutdown_relay_begin()`、`cplat_internal_cleanup_register()` での `CPLAT_ERR_UNSUPPORTED` 返却、`ensure_signal_worker()` とその呼び出し 3 か所の削除、中継の `relay_open_doorbell()` の作り直し呼び出しの削除とコメント更新 |
| `app/cplat/prod/include/cplat/runtime/shutdown.h` | `cplat_shutdown_register()` の `fork()` の子の契約の書き換え、2 つの登録関数の `@return` への `@ref CPLAT_ERR_UNSUPPORTED` の追加 |
| `app/cplat/prod/include/cplat/runtime/process.h` | `cplat_process_run_sync()` と `cplat_process_run_shell_sync()` の `@return` / `@retval` への `CPLAT_ERR_UNSUPPORTED` の追加 |
| `app/cplat/prod/include_internal/cplat/runtime/shutdown_relay.h` | `cplat_internal_shutdown_relay_begin()` の Doxygen への `CPLAT_ERR_UNSUPPORTED` の追記 |
| `app/cplat/prod/include_internal/cplat/runtime/shutdown_internal.h` | `cplat_internal_cleanup_register()` の `@retval` への `CPLAT_ERR_UNSUPPORTED` の追加 |
| `app/cplat/docs/prerequisites.md` | 「fork した子プロセス」節の契約の書き換えと、終了処理以外の cplat 関数は POSIX の `fork()` の規則に従う記述の追加 |
| `app/cplat/docs/functional-spec/runtime.md` | 「前提と制約」への、終了処理の状態を引き継がない前提の追記 |
| `app/cplat/docs/api-cheatsheet.md` | 登録 2 関数、`cplat_exit` / `exit`、および中継対象の同期の実行に対する `fork()` の子での振る舞いの追記 |
| `framework/testfw/libsrc/testfw_gtest_main/testfw_gtest_main.cc` | 未指定時の `death_test_style` を `"threadsafe"` に設定 |
| `framework/testfw/libsrc/gtest_wrapmain/gtest_wrapmain.cc` | 未指定時の `death_test_style` を `"threadsafe"` に設定 |
| `framework/testfw/docs/how-to-test.md` | 死亡テストの子がテスト本体を最初から実行し直す前提の追記 |
| `framework/testfw/docs/how-to-mock.md` | 「呼び出し口のガードと破棄の待ち」節への前提 2 点の追記。同じ節の既存の記述 (ガードの役割、破棄の待ちと上限、上限を超えたときの直し方) は変えない |
| `app/cplat/test/src/libcplatTest/runtime/processTest/processTest.cc` | 中継の 4 シナリオの役の表と本体の両 OS 共通化、Linux の `EXPECT_EXIT` の 4 テストの廃止 |
| `app/cplat/test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc` | 作り直しの 3 テストと専用補助関数の削除、拒否 (ロック保持中の `fork()` を含む) と `exit()` の 2 テストの追加 |
| `app/porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c` | `run_fork_server()` の子と `worker_loop()` の `exit(0)`、`exit(1)` を `cplat_exit()` へ変更し、関連コメントを新契約に合わせて更新 |
| `app/cplat/docs/account-session-manual-verification.md` | 付録 `cplatverify` への `service-events` サブコマンド追加、M9・DLL 複製元・後始末からの `service-sample` 参照の完全除去 |
| `app/cplat/docs/prompts/current/261212-cplat-defect-suspects-backlog.md` | BL-001 から BL-004 までの状態・継続経緯・最終状態の随時更新 |

`app/cplat/prod/libsrc/cplat/runtime/process.c` の本体、`argparser.c`、`elevated_process.c`、`test/src/libcplatTest/exportTest/exportTest.cc`、および `mock_cplat` は変更しません。

## テストの追加と期待する結果

Table: 変更・追加・削除するテストと期待する結果

| テスト ディレクトリ | 区分 | テスト内容と期待 |
|---|---|---|
| `app/cplat/test/src/libcplatTest/runtime/shutdownTest` | 維持 | `test_forked_child_terminates_by_default_without_reregistration`: 親で終了要求コールバックを登録した後の子が `SIGTERM` を受けると、コールバックを呼ばずに `SIGTERM` の既定の動作で終了する |
| `app/cplat/test/src/libcplatTest/runtime/shutdownTest` | 削除 | `test_forked_child_recreates_worker_on_reregistration`、`test_forked_child_reregistration_fails_when_worker_creation_fails`、`test_forked_child_defers_signal_while_relay_waiter_without_reregistration` |
| `app/cplat/test/src/libcplatTest/runtime/shutdownTest` | 追加 | 親で終了処理を準備した後の子で、`cplat_shutdown_register()`、`cplat_shutdown_request_register()`、`cplat_internal_shutdown_relay_begin()`、`cplat_internal_cleanup_register()` が `CPLAT_ERR_UNSUPPORTED` を返す。親の別スレッドが終了処理のロックを保持した状態で `fork()` しても子が停止しない |
| `app/cplat/test/src/libcplatTest/runtime/shutdownTest` | 追加 | 親で終了コールバックと内部の後始末を登録した後の子が `exit()` で終了しても、いずれも呼ばれない |
| `app/cplat/test/src/libcplatTest/runtime/processTest` | 置換 | `EXPECT_EXIT` の 4 テストを廃止し、両 OS 共通の役 (`parent-relay`、`parent-plain`、`parent-deferred`、`parent-canceled`) による自己再起動テストへ統一する。各シナリオの終了コードと出力の期待は既存と同じ |
| Linux の死亡テストを持つ 8 ディレクトリ | 回帰確認 | `threadsafe` 方式の下ですべて成功し、`.warn` が発生しない |

## 永続的な知見の反映計画

Table: 永続的に残す知見と反映先

| 反映先 | 反映する知見 |
|---|---|
| `app/cplat/docs/prerequisites.md` | 終了処理の状態は実行ファイルを読み込んで始まったプロセスに属し子プロセスへ引き継がないこと、Linux で `exec` しない `fork()` の子の 3 つの振る舞い (シグナル、`exit()`、登録と中継)、およびそれ以外の cplat 関数の利用範囲は POSIX の `fork()` の規則に従うこと |
| `app/cplat/docs/functional-spec/runtime.md` | 「前提と制約」に、終了処理の状態が子プロセスへ引き継がれない前提と、その他の利用範囲が OS の `fork` の規則に従うこと |
| `app/cplat/docs/api-cheatsheet.md` | 公開 API の逆引きに、Linux で `exec` しない `fork()` の子で `CPLAT_ERR_UNSUPPORTED` となる関数と、`exit()` / `cplat_exit()` で親のコールバックが呼ばれないこと |
| `shutdown.h`、`process.h`、`shutdown_relay.h`、`shutdown_internal.h`、`shutdown.c` のコメント | 公開・内部ヘッダーの契約と戻り値、および `shutdown_atfork_child()` が不可分の印を立てる理由と `relay_open_doorbell()` が初回作成専用である旨 |
| `app/porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c` のコメント | 誤った `cplat_exit()` 回避理由の除去と、新契約に基づく `cplat_exit()` 使用理由 |
| `framework/testfw/docs/how-to-test.md` | testfw の死亡テストが両 OS で実行ファイルを起動し直す方式であり、死亡の文より前の Arrange が親と子の両方で実行されること |
| `framework/testfw/docs/how-to-mock.md` | 呼び出し口のガードの前提 2 点 (mock の生成と破棄はテスト本体スレッドのみ、別スレッドが消費する失敗注入はそのスレッド停止後に変更) |

## 受入条件と検証手順

### 受入条件

- Linux で `exec` しない `fork()` の子において、終了のシグナルは既定の動作で終了し、`exit()` と `cplat_exit()` は親のコールバックと内部の後始末を呼ばず、登録 2 関数、内部の後始末の登録 (`cplat_internal_cleanup_register()`)、および中継の対象の同期の実行はロックと `cplat_call_once()` に触れずに `CPLAT_ERR_UNSUPPORTED` を返すこと。
- 親の別スレッドが終了処理のロックを保持した状態で `fork()` しても、子での登録 (内部の後始末の登録を含む) と中継の開始が停止せずに `CPLAT_ERR_UNSUPPORTED` を返すこと。
- `shutdown.c` から `ensure_signal_worker()` とその呼び出し、および中継の `relay_open_doorbell()` の作り直しの呼び出しが削除されていること。
- `shutdown.h`、`process.h`、`shutdown_relay.h`、`shutdown_internal.h`、`prerequisites.md`、`runtime.md`、`api-cheatsheet.md` の記載が実装と一致していること。
- `framework/testfw` の 2 つの main で `death_test_style` の既定が `"threadsafe"` になり、`--gtest_death_test_style` の明示指定が優先されること。
- `processTest` の中継の 4 シナリオが両 OS 共通の役で動作し、Linux の `EXPECT_EXIT` の 4 テストが削除されていること。
- `tcpServer_linux.c` の子プロセスが `cplat_exit()` で終了し、誤った理由コメントが残っていないこと。
- `account-session-manual-verification.md` に `service-sample` への参照が 0 件であること (手動の M9 の実機検証は本案件では実施しません)。
- `how-to-mock.md` にガードの前提 2 点が追記され、一律の禁止規則が含まれていないこと。
- 対象範囲の局所ビルドと局所テストが両 OS で成功し、変更に伴う `.warn` がないこと。
- 変更したすべての Markdown ファイルに `text_style_jp.py --dry-run` と `--in-place` を適用し、不自然な変換がないこと。

### 検証の範囲 (局所検証)

全体テストは行わず、死亡テストを持つディレクトリと変更したディレクトリに絞って検証します。  
ライブラリのディレクトリで `make` を実行してから、利用するテストのディレクトリで `make` と `make test` を実行します。

- **Linux**:
    - `framework/testfw`: `libsrc/testfw_gtest_main` と `libsrc/gtest_wrapmain` の `make`、`test` の `make` と `make test`
    - `app/cplat`: `prod/libsrc/cplat` の `make` と、Linux の死亡テストを持つ次の 7 ディレクトリの `make` と `make test`
        - `test/src/libcplatTest/crt/unistdTest`
        - `test/src/libcplatTest/runtime/abortTest`
        - `test/src/libcplatTest/runtime/processTest`
        - `test/src/libcplatTest/runtime/shutdownTest`
        - `test/src/libcplatTest/runtime/stackLimitTest`
        - `test/src/libcplatTest/service/serviceLinuxEventsTest`
        - `test/src/libcplatTest/sync/syncTest`
    - `app/porter`: `prod/src/cmd/tech-sample/tcpServer` の `make` と、`test/src/cmd/linux/tcpServerLinuxTest` の `make` と `make test`
- **Windows** (Windows のセッションで実施):
    - `framework/testfw`: `libsrc/testfw_gtest_main` と `libsrc/gtest_wrapmain` の `make`
    - `app/cplat`: `prod/libsrc/cplat` の `make` と、`test/src/libcplatTest/runtime/processTest` と `test/src/libcplatTest/runtime/shutdownTest` の `make` と `make test`
    - `app/porter`: `test/src/cmd/windows/tcpServerWindowsTest` の `make test`
- **共通**:
    - ビルドとテストを実行した対象範囲の内容がある `.warn` ファイルの確認。
    - 変更したすべての Markdown ファイルに対する `python3 framework/docsfw/bin/text_style_jp.py --dry-run <file>` および問題がない場合の `--in-place` の実行。
    - `app/cplat/docs/account-session-manual-verification.md` に `service-sample` / `service_sample` が残っていないことの確認。

## 作業の順序

`how-to-mock.md` の追記は、`framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race` が定めたガードの仕組みと待ちの上限の記述を変えず、その前提だけを加えます。  
対策元 `app/cplat/docs/prompts/current/261212-cplat-defect-suspects-backlog.md` の状態は、第 1 ゲートの通過後から、スキルの手順に従って各時点で更新します。

1. **対策元の状態更新 (設計時)**: 第 1 ゲート通過と本最終仕様の作成に伴い、BL-001 から BL-004 の下流文書と確定方針を対策元に追記し、実装対象の状態を更新する。
2. **cplat の契約と実装の変更**: `shutdown.c`、`shutdown.h`、`process.h`、`shutdown_relay.h`、`shutdown_internal.h`、`prerequisites.md`、`runtime.md`、`api-cheatsheet.md` を同じまとまりで変更する。
3. **account-session の手動検証手順の更新**: `account-session-manual-verification.md` の付録に `service-events` を追加し、M9・DLL 複製元・後始末から `service-sample` の参照をすべて外す。
4. **porter の tcpServer の更新**: `tcpServer_linux.c` の子の終了を `cplat_exit()` に改め、コメントを更新する。
5. **testfw の変更**: `testfw_gtest_main.cc`、`gtest_wrapmain.cc`、`how-to-test.md`、`how-to-mock.md` を更新する。
6. **cplat のテストの更新**: `shutdownTest.cc` の置き換えと、`processTest.cc` の両 OS 共通化を実施する。
7. **局所検証と機械整形**: 上記の検証範囲で Linux と Windows の `make`・`make test`・`.warn` の確認と、変更 Markdown への `text_style_jp.py` 適用を行う。
8. **対策元の状態更新 (実装・検証時と整理時)**: 各課題の検証が完了した時点で「対応済み」(BL-004 は先行案件の状態を付記して確認完了) に更新し、第 3 ゲート前に最終状態を確認する。

> [!NOTE]
> `261212-cplat-defect-suspects-backlog.md` の 4 件が閉じた後の `docs/prompts/past/` への移動は、Git の操作を伴うため、別途ユーザーの指示を受けて行います。
