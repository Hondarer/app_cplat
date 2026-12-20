<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 17:27:33 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-fork-child-contract-overview.md` (削除あり)
下流文書: `261220-cplat-fork-child-contract-lightadr.md`、`261220-cplat-fork-child-contract-design.md`、`261220-cplat-fork-child-contract-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat の fork 子契約と残課題 検討

## 明確化のための確認項目

### Q-001 exec しない fork の子と終了処理の状態の契約

**Status**

解決済み

**Question**

Linux で `exec` せずに `fork()` した子へ、cplat の終了処理の状態 (親が登録したコールバック、専用のスレッド、中継) をどう扱う契約にしますか。

**Context**

- **この Q の位置づけ**: Q-001 から Q-003 で cplat の契約の全体を、[Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式) から [Q-006](#q-006-shutdowntest-の-fork-テストの扱い) でテストの構成を、[Q-007](#q-007-porter-の-tcpserver-の-fork-の子の終わり方) で利用する app の結合を決めます。[Q-008](#q-008-account-session-の-m9-の検証用サービス) 以降は、対策元の残りの項目と進め方です。
- **問題の本質**: 対策元の BL-002 と BL-003 は、`shutdown.c` のロックやテストの前提という局所の指摘です。現行のコードを照合すると、根は 1 つです。
    - cplat の公開 API には `fork()` がありません。プロセスの起動は `cplat_process_start()` などの「起動して実行ファイルを読み込む」形だけです (Linux は `fork()` から `execve()`、Windows は `CreateProcess`)。Windows のプロセスは常に白紙の状態で始まります。
    - それにもかかわらず、`shutdown.c` だけが「`exec` しない `fork()` の子で、登録し直すと専用のスレッドを作り直す」という Linux だけの契約を持っています ([shutdown.h](../../../prod/include/cplat/runtime/shutdown.h) の 124–128 行、[prerequisites.md](../../prerequisites.md) の 74–85 行)。
    - この契約は POSIX の前提と両立しません。cplat の終了処理を準備した親は専用のスレッドを持つため、その `fork()` は必ずマルチスレッドです。子は `exec` まで async-signal-safe な操作しか行えません。一方、作り直しは `cplat_malloc()` と `pthread_create()` を呼びます ([shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 1186–1268 行)。
    - 文書と実装も食い違っています。prerequisites.md の 81 行は「親で登録したコールバックも、子では呼ばれません」と書きます。しかし `atexit()` の登録は `fork()` で引き継がれ、`shutdown_atexit_callback()` (shutdown.c の 894–903 行) は子かどうかを見ません。そのため、子が `exit()` すると、親のコールバックと内部の後始末が子の中で走り、`s_shutdown_lock` を取ります (804 行)。BL-002 の「ロックを持ったまま `fork()` すると止まる」は、子で登録し直さなくても `exit()` だけで起こります。
    - この Linux だけの契約を使っているのは、cplat 自身のテストだけです。gtest の死亡テストの既定の方式 (`fast`) は `exec` しない `fork()` で子を作ります ([gtest-port.h](../../../../../framework/testfw/gtest/include/gtest/internal/gtest-port.h) の 854 行)。Windows の gtest は常にテストの実行ファイルを起動し直します。processTest は同じ中継の 4 シナリオを、Linux は `EXPECT_EXIT`、Windows は自己再起動の役 (`--cplat-process-test-role=`) で二重に実装しています。
    - `pthread_atfork()` を使うモジュールは `shutdown.c` だけです。tracer、console、ロック、once は `fork()` を考慮していません。「`fork()` の子の支援」はパッケージの契約ではなく、1 モジュールの局所の作り込みです。
- **推奨する最終像**: 次の 1 文の契約に両 OS をそろえます。

> cplat のプロセスの状態 (終了処理の登録、専用のスレッド、中継) は、実行ファイルを読み込んで始まったプロセスに属し、子プロセスへ引き継ぎません。

```text
[推奨する最終像]

契約 (prerequisites.md に 1 か所、shutdown.h と process.h からは参照)
  - 子プロセスは、親の終了処理の登録を引き継がない (Windows は OS の性質、Linux は cplat が保証)
  - Linux で exec しない fork() の子では、cplat の終了処理は働かない:
      終了のシグナル → 既定の動作 (現行どおり)
      exit()         → cplat のコールバックも内部の後始末も呼ばない (新規)
      登録と中継の対象の実行 → CPLAT_ERR_UNSUPPORTED (新規、ロックに触れない)
  - そのほかの関数の使用は POSIX の fork() の規則に従う

実装 (shutdown.c)
  - 子のハンドラーは「fork() の子である」印を立てる (不可分の変数の書き込み 1 つを追加)
  - 削除: ensure_signal_worker() とその呼び出し 3 か所、中継の通知の資源の作り直し
  - 追加しない: pthread_atfork() の準備と親のハンドラー、ロックの再初期化

テスト
  - testfw: 死亡テストを両 OS で「起動し直した子」で動かす (gtest の threadsafe 方式)
  - processTest: 中継のシナリオを 1 組の役にまとめ、両 OS で自己再起動して動かす
  - shutdownTest: fork() の子の 4 テストを、新しい契約の確認に置き換える

利用する app
  - porter の tcpServer (exec しない fork() の見本) は、子も cplat_exit() で終え、コメントを契約に合わせる
```

Figure: 推奨する最終像の全体

- **BL-002 の指摘の経緯**: 現行の契約は「子は登録し直すまで既定の動作で終わり、登録し直すと専用のスレッドを作り直す。その後は親で登録したコールバックも子で呼ばれる」です。BL-002 は、この契約を保ったままロックを守る案 (`pthread_atfork()` の準備と親のハンドラー) を推奨しています。
- **根拠資料**:
    - [shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c): 249・321 行 (登録での `ensure_signal_worker()`)、478–486 行 (中継の対象の登録での作り直し)、498–505 行 (通知の資源の作り直し)、894–903 行 (`shutdown_atexit_callback()`。子かどうかを見ない)、912–927 行 (専用のスレッドがなければ既定の動作)、1171–1180 行 (`pthread_atfork(NULL, NULL, shutdown_atfork_child)`)、1186–1204 行 (`ensure_signal_worker()`)、1280–1299 行 (`shutdown_atfork_child()`)、1522–1545 行 (`relay_defer_signal()`。子に引き継いだ待機中の数を見る)
    - [shutdown.h](../../../prod/include/cplat/runtime/shutdown.h) の 124–128 行、[prerequisites.md](../../prerequisites.md) の 74–85 行
    - [process.h](../../../prod/include/cplat/runtime/process.h) の 348 行 (`cplat_process_start()`)、489 行 (`cplat_process_run_sync()`)
    - POSIX の `fork()`: マルチスレッドのプロセスの子は、`exec` まで async-signal-safe な操作だけを行える ([fork](https://pubs.opengroup.org/onlinepubs/9799919799/functions/fork.html))
- **現行で子に引き継がれる状態 (事実)**: 子のハンドラーが戻すのは `s_signal_ready` と 2 つの eventfd だけです。`s_relay_waiters` (親のスレッドのスタックを指す一覧)、`s_relay_active` (待機中の数)、`s_shutdown_started`、once の状態、ロックの保持の状態は、親の断面のまま子に残ります。親が中継の待機中に `fork()` した子で登録し直すと、`relay_defer_signal()` が引き継いだ数を見て終了を保留し、保留を解く実行が子にいないまま残ると推論できます (コードからの推論で、実行では未確認)。
- **各案の最終像**:

```c
/* 案 A (推奨): 子では終了処理を働かせない (状態を引き継がない) */
/* shutdown.h */
 *  終了処理の登録は、登録したプロセスに属し、子プロセスへは引き継ぎません。
 *  Linux で `exec` せずに `fork()` した子では、親が登録したコールバックを呼ばず、
 *  本関数は @ref CPLAT_ERR_UNSUPPORTED を返します (Q-002 の案 A の場合)。

/* shutdown.c (Linux) */
static cplat_atomic_i32 s_forked_child = CPLAT_ATOMIC_INIT(0);

static void shutdown_atfork_child(void)
{
    cplat_atomic_store_i32(&s_forked_child, 1, CPLAT_MEMORY_ORDER_SEQ_CST); /* 追加 */
    cplat_atomic_store_i32(&s_signal_ready, 0, CPLAT_MEMORY_ORDER_SEQ_CST);
    /* eventfd を閉じる (現行どおり) */
}

static void shutdown_atexit_callback(void)
{
    if (shutdown_in_forked_child()) /* Windows では常に 0 */
    {
        return; /* 親の登録を子で実行しない。ロックにも触れない。 */
    }
    /* 現行どおり */
}
/* 削除: ensure_signal_worker()、登録と中継の対象の登録での作り直し、relay_open_doorbell() の作り直しの経路 */
```

```c
/* 案 B: 現行の支援を保ち、BL-002 の pthread_atfork() の準備と親のハンドラーを加える */
static void shutdown_atfork_prepare(void) { lock(s_shutdown_lock); lock(s_relay_lock); }
static void shutdown_atfork_parent(void)  { unlock(s_relay_lock); unlock(s_shutdown_lock); }
static void shutdown_atfork_child(void)
{
    reinit(s_shutdown_lock); reinit(s_relay_lock);      /* pthread_mutex_init() は async-signal-safe でない */
    s_relay_waiters = NULL; s_relay_active = 0;         /* 版 1 の Q-005 の案 */
    /* 現行の処理 */
}
/* 残る問題: cplat_call_once() が実行中のまま fork() された場合のスピン、作り直しの cplat_malloc() と
 * pthread_create()、コールバックの先 (tracer など) のロック、s_shutdown_started の引き継ぎ。
 * cplat_process_start() の fork() にもロックの取得が加わる。 */
```

```c
/* 案 C: 契約で非対応と書くだけにする (実装は作り直しの削除だけ) */
/* 子の exit() で親のコールバックが走り、ロックを取る経路が残る。 */
```

- **Windows との対称性**: 案 A では、両 OS で「子プロセスは親の登録を引き継がない」が成り立ちます。Windows の子は常に白紙で始まり、Linux の `exec` する子も同じです。Linux の `exec` しない子だけが、cplat の処理を何もしない状態になります。
- **文書の同期**: 案 A と案 C は公開の契約を変えるため、`app/cplat/AGENTS.md` の規則により、shutdown.h、process.h (中継の対象の実行の戻り値)、prerequisites.md、`docs/functional-spec/runtime.md` の「前提と制約」、`docs/api-cheatsheet.md` を同じ変更で更新します。公開関数の追加と削除はないため、エクスポート テストと `mock_cplat` は変わりません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 子プロセスへ終了処理の状態を引き継がない契約にする。`exec` しない `fork()` の子では、終了のシグナルは既定の動作、`exit()` では cplat の処理を何も呼ばず、専用のスレッドの作り直しを削除する
- ➖ B: 現行の支援 (子で登録し直すと作り直す) を保ち、`pthread_atfork()` の準備と親のハンドラーでロックを守る
- ➖ C: 非対応と文書に書き、作り直しの処理を削除するだけにする (子の `exit()` の扱いは変えない)
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 > 両 OS で対称な契約 > 実装の簡素さ  
理由: 案 A は、BL-002 のロックの問題を「子がロックに触れる経路をなくす」ことで根から消します。子のハンドラーに不可分の変数の書き込みを 1 つ加えるだけで、async-signal-safe の条件を保てます。また、作り直しの処理を丸ごと削除できるため、実装は今より小さくなります。案 B は shutdown の 2 つのロックしか守れず、once、メモリの確保、コールバックの先のロックは残ります。さらに、`exec` へ進むすべての `fork()` にロックの取得を加えます。案 C は、子の `exit()` で親のコールバックが走る問題を残します。  
制約: 案 A の採用時は、`exec` しない `fork()` の子で cplat の終了処理を使うテスト (shutdownTest の 4 件、processTest の `EXPECT_EXIT` の 4 件、死亡テストの中で登録するテスト) の構成を [Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式) から [Q-006](#q-006-shutdowntest-の-fork-テストの扱い) で改めます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-002](#q-002-fork-の子での登録と中継の対象の実行の結果)、[Q-003](#q-003-fork-の子で使える-cplat-の関数の範囲)、[Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式)、[Q-006](#q-006-shutdowntest-の-fork-テストの扱い)、[Q-007](#q-007-porter-の-tcpserver-の-fork-の子の終わり方)

### Q-002 fork の子での登録と中継の対象の実行の結果

**Status**

解決済み

**Question**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) で案 A を選ぶ場合、`exec` しない `fork()` の子で呼ばれた `cplat_shutdown_register()`、`cplat_shutdown_request_register()`、中継の対象の同期の実行 (子孫の管理を有効にした `cplat_process_run_sync()` と `cplat_process_run_shell_sync()`) は、どう終わりますか。

**Context**

- **経緯と背景**: 子を検出できるのは、親が終了処理を準備した後 (子のハンドラーを登録した後) の `fork()` です。準備していない親の子には cplat の状態がなく、引き継ぐものもありません。検出した子で、登録をどう扱うかを決めます。
- **根拠資料**:
    - [coding-guideline.md](../../coding-guideline.md) の 51 行 (`CPLAT_ERR_UNSUPPORTED` は「現在のプラットフォームまたは状態での非サポート操作」)
    - [console.c](../../../prod/libsrc/cplat/console/console.c) の 742–751 行 (Windows の `cplat_console_init()` は登録の失敗を診断ログに残して続ける)
    - [tracer.c](../../../prod/libsrc/cplat/trace/tracer.c) の 1688–1691 行 (tracer も内部で登録する)
    - [struct_meta_gen_emit.c](../../../../struct-meta/prod/src/cmd/struct-meta-gen/struct_meta_gen_emit.c) の 1141 行 (生成コードは戻り値を捨てる)
- **各案の振る舞い**:

```c
/* 案 A (推奨): 戻り値で拒否する。once にもロックにも触れずに戻る */
int cplat_shutdown_register(cplat_shutdown_fn callback, void *context)
{
    if (shutdown_in_forked_child())
    {
        return CPLAT_ERR_UNSUPPORTED;
    }
    /* 現行どおり (ensure_signal_worker() の呼び出しは削除) */
}
/* 中継の対象の実行は、起動せずに CPLAT_ERR_UNSUPPORTED を返す (process.h の @return に追加) */
```

```c
/* 案 B: 誤用として abort() で止める (CoreFoundation などの事例に近い) */
if (shutdown_in_forked_child())
{
    abort(); /* async-signal-safe。CPLAT_ABORT は abort のコールバックを呼ぶため使わない */
}
/* 内部の登録者 (tracer、Windows の console) や、戻り値を捨てる生成コードも子では止まる */
```

```c
/* 案 C: 検出しない。子での呼び出しは未定義と文書に書くだけ */
/* once の実行中やロックの保持中に fork() された場合に止まるおそれが残る */
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) ロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す (中継の対象の実行は起動しない)
- ➖ B: `abort()` で止める
- ➖ C: 検出せず、未定義と文書に書く
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 > C 標準と同じ使い勝手 (戻り値による失敗)  
理由: 子での登録の失敗は「子でコールバックが動かない」だけで、[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) の案 A の契約どおりの安全な結果です。既存の結果コードの意味にも合い、シグネチャは変わりません。案 B は誤用が目立つ一方、内部で登録する tracer などの使い方まで止めてしまいます。案 C は止まる経路を残します。  
制約: 戻り値の集合が増えるため、shutdown.h と process.h の `@return`、`docs/api-cheatsheet.md` を同期します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-006](#q-006-shutdowntest-の-fork-テストの扱い)

### Q-003 fork の子で使える cplat の関数の範囲

**Status**

解決済み

**Question**

`exec` しない `fork()` の子で、終了処理以外の cplat の関数を使ってよい範囲を、公開の契約 (prerequisites.md) にどう書きますか。

**Context**

- **経緯と背景**: [Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) は終了処理の扱いだけを決めます。ほかの関数 (`cplat_malloc()`、`cplat_close()` など) を子で使えるかは、現在どの文書にも書かれていません。
- **利用の実例 (事実)**: [tcpServer_linux.c](../../../../porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c) の 169 行と 243 行は、`exec` しない `fork()` の子で `cplat_close()` と `cplat_free()` を使います。この親は Linux では終了処理を準備しません (Linux の `cplat_console_init()` は空の関数です。[console.c](../../../prod/libsrc/cplat/console/console.c) の 1132 行)。したがって、`fork()` の時点で単一スレッドであり、POSIX 上は子で何を呼んでも問題ありません。
- **各案の記述例**:

```markdown
<!-- 案 A (推奨): POSIX の規則に従うと書き、cplat が加える条件は終了処理だけにする -->
`exec` しない `fork()` の子での cplat の関数の使用は、POSIX の `fork()` の規則に従います。
`fork()` の時点でマルチスレッドだった子は、`exec` または `_exit()` まで async-signal-safe な操作だけを行えます。
cplat の終了処理を準備したプロセスは専用のスレッドを持つため、常にマルチスレッドです。
終了処理は、`fork()` の時点のスレッドの数に関係なく、子では働きません。
```

```markdown
<!-- 案 B: 一律に禁止する -->
cplat を使うプロセスで `exec` せずに `fork()` した子は、`exec` または `_exit()` まで cplat の関数を呼びません。
<!-- porter の tcpServer は契約違反になり、子の処理を作り直す必要がある -->
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) POSIX の `fork()` の規則に従うと書き、cplat が加える条件は終了処理 (子では働かない) だけにする
- ➖ B: `exec` または `_exit()` まで cplat の関数を一律に呼ばない契約にする
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: C 標準と同じ使い勝手 (POSIX と同じ規則) > 世間の事例に近い両 OS 共通基盤  
理由: cplat のほとんどの関数は状態を持たない薄いラッパーで、POSIX 以上の制約を加える理由がありません。独自の条件を終了処理だけに絞ると、契約の記述が最も短くなります。案 B は、単一スレッドの `fork()` という正当な使い方 (tcpServer の見本) まで禁止します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-007](#q-007-porter-の-tcpserver-の-fork-の子の終わり方)

### Q-004 Linux の死亡テストの子プロセスの起動方式

**Status**

解決済み

**Question**

gtest の死亡テスト (`EXPECT_EXIT`、`EXPECT_DEATH` など) の子プロセスを、Linux でどう起動しますか。

**Context**

- **経緯と背景**: gtest の既定の方式 `fast` は、Linux で `exec` しない `fork()` の子でテストの文を実行します。Windows の gtest は `fork()` がないため、常にテストの実行ファイルを起動し直します。つまり、Linux の死亡テストだけが「cplat のプロセスではない子」で動いています。[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) の案 A を選ぶと、親で終了処理を準備した後の死亡テストの子では、終了処理が働かなくなります。BL-003 の「今は 1 件ずつ別のプロセスで動かすため成功している」も、この方式に由来します。
- **根拠資料**:
    - [gtest-port.h](../../../../../framework/testfw/gtest/include/gtest/internal/gtest-port.h) の 103–106 行 (`threadsafe` 方式の説明)、854 行 (`GTEST_DEFAULT_DEATH_TEST_STYLE "fast"`)
    - [testfw_gtest_main.cc](../../../../../framework/testfw/libsrc/testfw_gtest_main/testfw_gtest_main.cc) の 7–13 行、[gtest_wrapmain.cc](../../../../../framework/testfw/libsrc/gtest_wrapmain/gtest_wrapmain.cc) の 9–15 行 (testfw の 2 つの main)
    - [exec_test_c_cpp.sh](../../../../../framework/testfw/bin_internal/exec_test_c_cpp.sh) の 262 行 (testfw はテストを 1 件ずつ `--gtest_filter` で実行する)
- **死亡テストの分布 (事実)**: cplat の 10 ファイル (abortTest 9 件、shutdownTest 15 件、processTest 8 件、syncAdditionalFailureTest 8 件など) と、porter の 2 ファイル (tcpServerLinuxTest 2 件、tcpServerWindowsTest 14 件) です。
- **各案の最終像**:

```cpp
// 案 A (推奨): testfw の 2 つの main で threadsafe にする (Windows では効果がなく、両 OS で「起動し直した子」になる)
int main(int argc, char **argv)
{
    ScopedConsoleUtf8 scoped_console_utf8;
    printf("Running main() from %s\n", __FILE__);
    InitGoogleTest(&argc, argv);
    GTEST_FLAG_SET(death_test_style, "threadsafe"); // --gtest_death_test_style の指定が優先されるよう、指定がない場合だけ設定する
    return RUN_ALL_TESTS();
}
```

```text
案 B: cplat のテストだけ threadsafe にする (環境変数 GTEST_DEATH_TEST_STYLE をテストの makepart.mk で設定するなど)
- porter など、ほかの app の死亡テストは fast のまま残り、OS で意味が異なる状態が続く。

案 C: fast のまま、Q-001 の契約に触れるテストを個別に直す
- 親で終了処理を準備した後に、死亡テストの子で登録するテストを洗い出して直し続ける必要がある。
```

- **threadsafe 方式の影響 (事実と推論)**: 子は main から起動し直し、テストの本体を最初から実行して、死亡の文に達した時点で死亡の判定に入ります。死亡の文より前の Arrange は、親と子の両方で実行されます。親で作った一時ディレクトリなどを子が使うテストは壊れます (例: processTest の `managed_run_sync_defers_parent_termination_until_children_end` は、親と子で別の名前の一時ディレクトリを作ります。これは [Q-005](#q-005-processtest-の中継のシナリオの構成) で構成を変えます)。両 OS 共通の死亡テストは、すでに Windows で起動し直しに耐えています。確認が要るのは Linux だけの死亡テスト (shutdownTest、unistdFdTest、serviceLinuxRunTest、tcpServerLinuxTest) です。死亡テストごとに起動の時間が増えますが、件数から見て小さいと見込みます。
- **見立ての両論**: 独立した調査役 (Fable) も案 A を推奨しました。調査役は、gtest が Windows で常に起動し直すことを、このリポジトリでは未確認の知識としています。最終仕様の作成時に、gtest のソース (`gtest-death-test.cc`) で確かめます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) testfw の 2 つの main で `death_test_style` を `threadsafe` にし、両 OS で死亡テストの子を起動し直したプロセスにする
- ➖ B: cplat のテストだけ `threadsafe` にする
- ➖ C: `fast` のまま、契約に触れるテストを個別に直す
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 全 app で対称な最終形 > テストの実行方式への非依存  
理由: 案 A は 1 行の設定で、全 app の死亡テストを両 OS で同じ意味 (起動し直した新しいプロセス) にそろえます。テストの対象が、製品が前提とする「実行ファイルから始まったプロセス」になります。案 B は app ごとの差を残し、案 C は契約に触れるテストを探し続ける作業を残します。  
制約: framework の変更のため、全 app の Linux の死亡テストへ影響します。検証の範囲は [Q-011](#q-011-変更後の検証の範囲) で決めます。testfw の文書 (`how-to-test.md`) に、死亡テストの子が本体を最初から実行し直すことを書き加えます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-005](#q-005-processtest-の中継のシナリオの構成)、[Q-011](#q-011-変更後の検証の範囲)

### Q-005 processTest の中継のシナリオの構成

**Status**

解決済み

**Question**

processTest の中継の 4 シナリオ (終了要求の中継、中継しない実行、親の終了の保留、保留の間の取り消し) を、両 OS でどう構成しますか。

**Context**

- **経緯と背景**: 同じ 4 シナリオが、OS ごとに別の仕組みで二重に実装されています。Windows はコンソール制御イベントを送るため、新しいコンソールとプロセス グループで起動する必要があり、gtest の死亡テストでは表せません。
- **根拠資料**: [processTest.cc](../../../test/src/libcplatTest/runtime/processTest/processTest.cc)
    - Linux: 4239–4346 行 (`scenario_relay_and_continue()` など 4 つ)、4854–4919 行 (`EXPECT_EXIT` の 4 テスト)
    - Windows: 6566 行 (`--cplat-process-test-role=`)、7262–7378 行 (`parent-relay`、`parent-plain`、`parent-deferred`、`parent-canceled` の役)、7397–7455 行 (役の表と、静的な初期化での振り分け)
- **BL-003 との関係**: BL-003 が指摘した `managed_run_sync_returns_canceled_while_parent_termination_is_pending` の前提は、WBS 4.8 (コミット `655c53be`) ですでに解消しています。案 A では、このテストも自己再起動の役で動くため、「子で登録し直すか」という前提そのものがなくなります。
- **各案の最終像**:

```cpp
// 案 A (推奨): 役の表と役の本体を両 OS で 1 つにし、OS の差を 2 点に絞る
static const struct { const char *name; size_t arg_count; int (*fn)(const std::vector<std::string> &); } kRoles[] = {
    {"parent-relay", 2U, role_parent_relay},       // 両 OS 共通の本体
    {"parent-plain", 2U, role_parent_plain},
    {"parent-deferred", 2U, role_parent_deferred},
    {"parent-canceled", 2U, role_parent_canceled},
    /* child-* の役 */
};
// OS の差 1: 終了要求の送り方
static void send_shutdown_request_to_self(const std::string &dir);
//   Linux: kill(getpid(), SIGTERM)、Windows: GenerateConsoleCtrlEvent()
// OS の差 2: 補助の親の起動
static helper_result run_helper(const char *role, ...);
//   Linux: cplat_process_start() で自分を起動し直す、Windows: 新しいコンソールで起動する (現行)
// 役の振り分け: Linux は /proc/self/cmdline、Windows は __argv から、静的な初期化で読む
// see: https://man7.org/linux/man-pages/man5/proc_pid_cmdline.5.html
```

```text
案 B: Linux は EXPECT_EXIT のまま (Q-004 の threadsafe で起動し直す)、Windows は役のまま
- 二重の実装が残る。親の終了の保留のテストは、一時ディレクトリの受け渡しを直す必要がある。

案 C: 役の振り分けを testfw の main へ移し、ほかの app も自己再起動の役を使えるようにする
- 汎用の仕組みになるが、現在この仕組みを使うのは processTest だけである。
- 調査役 (Fable) は、振り分けを testfw へ移す案と、testfw の processController (framework/testfw/libsrc/test_com/) へ起動を寄せる案を、確かめる価値があるとしました。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 役の表と本体を両 OS 共通にし、Linux も自己再起動の役で動かす (`EXPECT_EXIT` の 4 テストを廃止する)
- ➖ B: Linux は `EXPECT_EXIT` のまま、Windows は役のままにする
- ➖ C: 役の振り分けを testfw の main へ移し、汎用の仕組みにする
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 両 OS で対称な構成 > 重複の除去 > 変更範囲の限定  
理由: 案 A は、同じシナリオを 1 回だけ書き、OS で違う 2 点 (終了要求の送り方と起動の関数) だけを分けます。製品の契約 (子プロセスは起動し直したプロセス) にもテスト自身が従います。案 C は汎用化の利点がありますが、使い手が processTest だけの現在は、testfw の main に役の振り分けを持ち込む理由が足りません。2 つ目の利用者が現れた時点で、案 C へ移せます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式)、[Q-012](#q-012-対策元の残課題一覧の更新時期)

### Q-006 shutdownTest の fork テストの扱い

**Status**

解決済み

**Question**

shutdownTest の、`fork()` した子で登録し直す 4 テストをどうしますか。

**Context**

- **経緯と背景**: [Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) の案 A では、作り直しの処理がなくなります。これらのテストは、`fork()` の子の振る舞いそのものを確かめるため、生の `fork()` を使う理由があります。
- **根拠資料**: [shutdownTest.cc](../../../test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc) の 1099–1248 行 (補助)、1252 行 (登録し直さない子は既定の動作で終わる)、1282 行 (登録し直すと作り直す)、1334 行 (作り直せないと `CPLAT_ERR_UNKNOWN`)、1368 行 (中継の対象の登録で作り直す)
- **各案の具体例**:

```text
案 A (推奨): 新しい契約を確かめる 3 テストに置き換える (Linux だけ)
1. 親で登録した後の子が終了のシグナルを受けると、コールバックを呼ばずに既定の動作で終わる (1252 行を維持)
2. 子で登録、終了要求の登録、中継の対象の登録が CPLAT_ERR_UNSUPPORTED を返す。
   親の別のスレッドが終了処理のロックを持った状態で fork() しても、子が止まらない (BL-002 の確認)
3. 子が exit() しても、親が登録した終了コールバックと内部の後始末が呼ばれない
削除: 1282、1334、1368 行 (作り直しの確認)

案 B: 1282、1334、1368 行を削除し、1252 行だけを残す
- 拒否と exit() の扱いが確かめられない。

案 C: 現行の 4 テストを維持する (Q-001 の案 B の場合だけ整合)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 1252 行を維持し、作り直しの 3 テストを、拒否 (ロックを持った状態の `fork()` を含む) と `exit()` の扱いを確かめる 2 テストに置き換える
- ➖ B: 作り直しの 3 テストを削除し、1252 行だけを残す
- ➖ C: 現行の 4 テストを維持する
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 公開の契約とテストの一致  
理由: 新しい契約の 3 つの振る舞い (シグナル、登録、`exit()`) を、それぞれ 1 回ずつ確かめます。BL-002 の「ロックを持ったまま `fork()` すると止まる」が起きないことも、テストで示せます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-002](#q-002-fork-の子での登録と中継の対象の実行の結果)

### Q-007 porter の tcpServer の fork の子の終わり方

**Status**

解決済み

**Question**

porter の tcpServer (`exec` しない `fork()` の見本) の子の終わり方と、その説明のコメントをどうしますか。

**Context**

- **経緯と背景**: tcpServer は、リポジトリで唯一、cplat を使うプロセスで `exec` しない `fork()` を行う製品のコードです。
- **根拠資料**: [tcpServer_linux.c](../../../../porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c) の 178–188 行、392–396 行 (「`cplat_exit()` は親が登録したシャットダウン コールバックを継承したまま実行してしまうため、生の `exit()` を使用する」)、[shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 289–302 行 (`cplat_exit()` は終了コードを記録して `exit()` を呼ぶだけ)
- **事実**: コメントの理由は誤りです。生の `exit()` も、`atexit()` を経由して同じコールバックを実行します。`cplat_exit()` との差は終了コードの記録だけです。現在の tcpServer は Linux で終了処理を登録しないため、実害はありません。
- **見立ての両論**: 調査役 (Fable) は、親が `cplat_console_init()` を呼ぶため、子の `exit(0)` がコンソールの終了コールバックを子で実行していると述べました。しかし Linux の `cplat_console_init()` は空の関数で、登録しません ([console.c](../../../prod/libsrc/cplat/console/console.c) の 1132 行)。この点は、調査役の見立てが事実と食い違っています。調査役は、子を `_exit()` で終える案と、Windows 版と同じ自己再起動へ寄せる案も挙げ、後者は fork の技法の見本という目的から採らないのが妥当としました。
- **各案の具体例**:

```c
/* 案 A (推奨): Q-001 の契約に合わせて、子も cplat_exit() で終え、コメントを契約に合わせる */
else if (pid == 0)
{
    /* exec しない fork() の子では、cplat は親が登録した終了処理を呼ばない (prerequisites.md)。 */
    (void)cplat_close(server_fd, NULL);
    g_session_fn(client_fd);
    cplat_exit(0);
}
```

```c
/* 案 B: exit(0) のまま、誤った理由のコメントだけを直す */
```

```c
/* 案 C: POSIX の慣用に合わせて、出力をフラッシュしてから _exit(0) で終える */
(void)fflush(stdout);
_exit(0);
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 子も `cplat_exit()` で終え、コメントを新しい契約の記述に合わせる
- ➖ B: `exit(0)` のまま、誤った理由のコメントだけを直す
- ➖ C: 出力をフラッシュしてから `_exit(0)` で終える
- ➖ D: 変更しない (別の案件で扱う)
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: app の書き方の対称性 (Linux と Windows、親と子で同じ終了の関数)  
理由: [Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) の案 A では、子での `cplat_exit()` は親の登録を呼ばないことが契約で保証されます。そのため、子だけ別の終了の関数を使う理由がなくなり、tcpServer の Linux 版と Windows 版、親と子が同じ書き方になります。案 C は POSIX の慣用ですが、cplat の契約に頼らない独自の書き方が 1 つ残ります。  
制約: [Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) で案 A 以外を選ぶ場合、案 A は成り立たず、案 B または案 C を選びます。porter の変更は、porter の局所の `make` と `make test` で確かめます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-003](#q-003-fork-の子で使える-cplat-の関数の範囲)

### Q-008 account-session の M9 の検証用サービス

**Status**

解決済み

**Question**

`app/cplat/docs/account-session-manual-verification.md` の M9 (サービスのセッションのイベント) で、個別 app (`service-sample`) の代わりに何を使いますか。

**Context**

- **経緯と背景**: BL-001 は 689 行の service-sample の README へのリンクを指摘しています。照合すると、service-sample への依存はリンクだけではありません。21 行 (表)、138–144 行 (Windows の DLL の複製元を `app\service-sample\prod\cbin` とする)、689–691 行、709–717 行、732–769 行、808–845 行が、service-sample の実行ファイル、ログ、実装のパスを使っています。
- **既存の仕組み (事実)**: この手順書は、M1 から M8 で、付録のソースからビルドする検証用プログラム `cplatverify` を使っています (97–148 行、865 行以降)。`cplatverify` は `service` サブコマンドで `cplat_service_run()` を呼び、サービスとして動きます (1481–1506 行)。`cplat_service_definition` には、イベントのコールバック `on_event` があります ([service.h](../../../prod/include/cplat/service/service.h) の 208 行、243 行)。
- **根拠資料**: [account-session-manual-verification.md](../../account-session-manual-verification.md)、[ipc-manual-verification.md](../../ipc-manual-verification.md) (コミット `b51dbc46` で個別 app へのリンクを条件の記述へ置き換えた前例)
- **各案の最終像**:

```c
/* 案 A (推奨): 付録の cplatverify に service-events サブコマンドを加え、M1 から M9 を 1 つの検証用プログラムで完結させる */
static void on_service_event(const cplat_service_event_info *info, void *user_data)
{
    /* 種別、セッション識別子、判明する場合はユーザーの識別子 (cplat_account_id_to_string()) を ASCII で書く */
}
/* main: argv[1] が "service-events" なら、on_event を設定して cplat_service_run() を呼ぶ */
```

```markdown
<!-- 案 A の手順の書き方 (抜粋) -->
M9 では、`cplatverify service-events <出力ファイル>` をサービスとして登録して使います。
登録と起動は、[検証用のサービスの登録 (Windows)](#検証用のサービスの登録-windows) と [root のサービスとしての実行 (Linux)](#root-のサービスとしての実行-linux) の手順に従います。
<!-- 138–144 行の DLL の複製元は、各依存先の app の出力 (prod\lib) へ改める。Windows の実際の配置は最終仕様の作成時に確かめる -->
```

```text
案 B: service-sample の記述を、検証用サービスが満たすべき条件の一般表現へ置き換える (版 1 の Q-001 案 A と Q-002 案 A)
- コマンドの例が具体的な実行ファイルを失い、実施者が検証用サービスを自分で用意する必要がある。

案 C: 689 行のリンクだけを外す
- 実行ファイル、ログ、実装のパスと DLL の複製元の依存が残る。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 付録の `cplatverify` にサービスのイベントを書くサブコマンドを加え、M9 と DLL の複製元を含めて、service-sample への参照をすべてなくす
- ➖ B: service-sample の記述を、検証用サービスが満たすべき条件の一般表現へ置き換える
- ➖ C: 689 行のリンクだけを外す
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: cplat 単独での手順の自己完結 > 手順の一貫性 (M1 から M9 で同じ検証用プログラム)  
理由: 案 A は、すでにある仕組み (付録のソース、サービスとしての実行) に数十行を加えるだけで、具体的なコマンドを保ったまま個別 app への依存をなくせます。案 B は依存をなくせますが、実施者に検証用サービスを用意させるため、手順が自己完結しません。**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

### Q-009 BL-004 の扱い

**Status**

解決済み

**Question**

対策元の BL-004 (スレッドが動いている間の mock の生成と破棄) を、本案件でどう扱いますか。

**Context**

- **事実**:
    1. `261217-testfw-mock-teardown-race` が、[mock_instance.h](../../../../../framework/testfw/include/mock_instance.h) に呼び出しのガードと、登録の解除での最大 10 秒の待ちを入れました (コミット `7ed7877`、`2edf2a8`)。cplat の mock の呼び出し口も移行済みです (コミット `b29b11f4`)。
    2. ipcClientTest の 7 か所は、サーバーを止めてから mock を作る形に直されています。ipcServerTest の 17 か所は、全件でサーバーの起動前に mock を作り、mock の破棄の前にサーバーを破棄しています。
    3. 同案件は、WBS 4.6 (CI の確認) が要注意、第 3 ゲートが一括提示待ちで、まだ最終承認されていません。
    4. BL-004 の「ほかに 14 本」は、現在の数と一致しません (`Mock_cplat` とスレッドを併用するのは、ipc の 2 ファイルを除いて 12 ファイル)。
- **根拠資料**: [261217-testfw-mock-teardown-race-design.md](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-design.md)、[261217-testfw-mock-teardown-race-overview.md](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md)
- **パッケージとしての位置づけ**: 破棄側の競合は、testfw の共通の仕組みで、全 app に対して一度に解消されています。cplat の個々のテストで書き方の規則を守らせる対策 (BL-004 の推奨) は、不要になりました。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `261217-testfw-mock-teardown-race` で対策済みとし、本案件では対策元の状態の更新だけを行う
- ➖ B: 残りの 12 ファイルを本案件で個別に精査する
- ➖ C: `261217-testfw-mock-teardown-race` の第 3 ゲートの承認まで保留する
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 共通の仕組みによる解消の尊重 > 重複作業の回避  
理由: 主問題は testfw の共通のガードで根から解消され、ipc の 24 か所にも残っていません。同案件の未完了の事項 (CI の確認と第 3 ゲート) は、状態の欄に書き添えます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-010](#q-010-testfw-の文書への-mock-の寿命の前提の追記)

### Q-010 testfw の文書への mock の寿命の前提の追記

**Status**

解決済み

**Question**

testfw の `how-to-mock.md` に、mock のガードが前提とする条件を書き加えますか。

**Context**

- **経緯と背景**: BL-004 の推奨は「バックグラウンドのスレッドが mock 経由の関数を呼んでいる間は、mock を生成も破棄もしない」規則を書くことでした。これは、`261217-testfw-mock-teardown-race` の設計の目的 (「テストを書く人が、スレッドと mock の寿命の関係を意識せずに済む」、design.md の 15 行) と矛盾します。
- **事実**: [how-to-mock.md](../../../../../framework/testfw/docs/how-to-mock.md) の 207–288 行は、ガードの仕組みと待ちの上限を説明しています。一方、ガードが前提とする「mock の生成と破棄はテストの本体のスレッドだけが行う」(design.md の 43 行。`mockInstanceCount` は不可分の変数ではない) と、「失敗の注入を使う場合は、注入を消費する別のスレッドを先に止める」は、どの文書にも書かれていません。
- **本案件との関係**: [Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式) の案 A を選ぶと、本案件は testfw の main と `how-to-test.md` を変更します。testfw の文書は、いずれにしても本案件の変更の範囲に入ります。
- **各案の具体例**:

```markdown
<!-- 案 A (推奨): how-to-mock.md のガードの節に、前提を 2 点だけ加える -->
mock の生成と破棄は、テストの本体のスレッドで行います。
失敗の注入 (`WillOnce` などで返す値を変える設定) を、別のスレッドが消費するテストでは、そのスレッドを止めてから注入を変えます。
```

```text
案 B: testfw の文書を変更しない
案 C: 「スレッドが動いている間は mock を生成も破棄もしない」一律の規則を書く (設計の目的と矛盾する)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `how-to-mock.md` のガードの節に、前提の 2 点だけを書き加える
- ➖ B: testfw の文書を変更しない
- ➖ C: 一律の禁止の規則を書く
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 正本の文書と実装の前提の一致 > 設計の目的との整合  
理由: 前提の 2 点は、ガードの設計が実際に置いている条件で、書いても設計の目的と矛盾しません。書かないと、前提を破るテストを書いたときに原因が文書から分かりません。testfw の文書は [Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式) でも変更するため、範囲を広げる負担は小さくなります。  
制約: `261217-testfw-mock-teardown-race` が未完了のため、同案件の記録と食い違わないよう、最終仕様で反映先を明記します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式)、[Q-009](#q-009-bl-004-の扱い)

### Q-011 変更後の検証の範囲

**Status**

解決済み

**Question**

推奨案どおりに変更した場合の検証を、どの範囲で行いますか。

**Context**

- **経緯と背景**: [Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式) の案 A は framework (testfw) を変更するため、全 app の Linux の死亡テストへ影響します。ルートの `AGENTS.md` は、framework にまたがる全体テストを、コストを説明してからユーザーに確かめるよう求めています。
- **推奨案で変わるもの**:
    - Linux: `shutdown.c`、shutdownTest、processTest、testfw の 2 つの main、porter の tcpServer
    - Windows: processTest の役の本体 (OS 共通化)、testfw の main (Windows では死亡テストの方式は変わらない)
    - 文書: shutdown.h、process.h、prerequisites.md、runtime.md、api-cheatsheet.md、account-session-manual-verification.md、testfw の how-to-test.md と how-to-mock.md
- **各案**:

```text
案 A (推奨): 死亡テストを持つディレクトリに絞った局所検証
- Linux: framework/testfw (make test)、app/cplat の死亡テストを持つ 10 ディレクトリ
  (runtime/shutdownTest、runtime/processTest、runtime/abortTest、runtime/stackLimitTest、crt/unistdTest、
   crypto/hkdfTest、service/serviceLinuxEventsTest、sync/syncTest など)、
  app/porter の tcpServerLinuxTest と tcpServer のビルド
- Windows: app/cplat の runtime/processTest と runtime/shutdownTest、app/porter の tcpServerWindowsTest
- 各ディレクトリの .warn の確認と、変更した Markdown ごとの text_style_jp.py
- 手動の M9 の実機検証は、手順の変更だけで、本案件では実施しない

案 B: Linux と Windows の全体テスト (Windows の cplat の全体テストは約 3 時間)
案 C: Linux の局所検証だけを行い、Windows は CI に委ねる
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 死亡テストを持つディレクトリと変更したディレクトリに絞って、両 OS で局所検証する
- ➖ B: Linux と Windows の全体テストを行う
- ➖ C: Linux の局所検証だけを行い、Windows は CI に委ねる
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 影響範囲の網羅 > 検証のコスト  
理由: testfw の変更が振る舞いを変えるのは、Linux の死亡テストだけです。死亡テストを持つディレクトリを列挙できるため、全体テストを行わなくても影響範囲を網羅できます。Windows は processTest の役の本体を変えるため、手元での確認が要ります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-004](#q-004-linux-の死亡テストの子プロセスの起動方式)、[Q-005](#q-005-processtest-の中継のシナリオの構成)

### Q-012 対策元の残課題一覧の更新時期

**Status**

解決済み

**Question**

対策元 `261212-cplat-defect-suspects-backlog.md` の BL-001 から BL-004 の状態を、いつ更新しますか。

**Context**

- **経緯と背景**: agree-before-implement スキルは、過去の `backlog.md` を対策する場合に、案件の開始、検討と設計、実装と検証、整理の各時点で状態を更新する手順を定めています。今回の版の作成では、依頼の制約により対策元を変更していません。
- **推奨案での各項目の行き先**: BL-001 は [Q-008](#q-008-account-session-の-m9-の検証用サービス)、BL-002 は [Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約) (ロックを守る対策ではなく、子がロックに触れない契約で解消)、BL-003 は [Q-005](#q-005-processtest-の中継のシナリオの構成) (前提は `655c53be` で解消済み、構成の変更で前提ごとなくなる)、BL-004 は [Q-009](#q-009-bl-004-の扱い) で決まります。
- **補足**: 4 件が閉じた後の `docs/prompts/past/` への移動は、Git の操作を伴うため、別に指示を受けて行います。
- **各案**:

```text
案 A (推奨): 第 1 ゲートの通過後から、スキルの手順どおり各時点で更新する
案 B: 第 3 ゲートの前に 1 回だけまとめて更新する
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 第 1 ゲートの通過後から、スキルの手順どおり各時点で更新する
- ➖ B: 第 3 ゲートの前に 1 回だけまとめて更新する
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: スキルの手順の遵守と、中断した場合の追跡のしやすさ  
理由: 各時点で更新すると、別のセッションが再開したときに、進行と根拠を対策元から追えます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-005](#q-005-processtest-の中継のシナリオの構成)、[Q-009](#q-009-bl-004-の扱い)

### Q-013 fork の子での内部の後始末の登録の結果

**Status**

解決済み

**Question**

Linux で `exec` せずに `fork()` した子で `cplat_internal_cleanup_register()` が呼ばれた場合、どう終わりますか。

**Context**

- **経緯と背景**: 第 1 ゲートの通過後、最終仕様の確認で、未決の点が見つかりました。[Q-002](#q-002-fork-の子での登録と中継の対象の実行の結果) の回答 (LADR-001) は、公開の登録 2 関数 (`cplat_shutdown_register()`、`cplat_shutdown_request_register()`) と中継の対象の実行を、子では「ロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す」と決めました。最終仕様の 45 から 47 行も、この 2 関数と `cplat_internal_shutdown_relay_begin()` だけに確認を入れます。内部の後始末を登録する `cplat_internal_cleanup_register()` は、どちらにも含まれていません。
- **子でロックに触れる経路**: [shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 703 から 731 行の `cplat_internal_cleanup_register()` は、`prepare_shutdown()` (1137 行) を通った後、717 行で `shutdown_lock()` を呼んで `s_shutdown_lock` を取ります。子では once の状態を親から引き継ぐため `prepare_shutdown()` は素通りし、ロックの取得に進みます。親の別のスレッドがこのロックを持ったまま `fork()` すると、子はここで止まります。これは最終仕様の受入条件 (273 行。親の別スレッドがロックを保持した状態で `fork()` しても子が停止しない) が防ごうとしている BL-002 と同じ形です。
- **子を検出できる条件**: 子の印を立てるハンドラーは、`init_signal_worker()` (1171 から 1180 行) が `pthread_atfork()` で登録し、同じ関数で専用のスレッドを起動します。そのため、子と判定されるのは、専用のスレッドを持つ、つまりマルチスレッドの親から `fork()` した子だけです。POSIX は、このような子に `exec` までは async-signal-safe な操作だけを認めています ([fork()](https://pubs.opengroup.org/onlinepubs/9799919799/functions/fork.html))。親が終了処理を準備していない子は検出されず、引き継ぐ状態もないため、現行どおり登録できます。
- **登録しても子では呼ばれないこと**: 最終仕様の 44 行により、子の `exit()` では `shutdown_atexit_callback()` が早期に戻り、`invoke_internal_cleanup()` を呼びません。子で登録した後始末は、どの案でも子では実行されません。
- **呼び出し元**:
    - [argparser.c](../../../prod/libsrc/cplat/argparser/argparser.c) の 3407 から 3420 行: 既定パーサーの初期化 (`cplat_call_once()` から 1 回だけ) で登録し、失敗すると既定パーサー用のロックを破棄して `NULL` にします。以後、3427 から 3432 行の `argparser_default_acquire()` は `NULL` を返し、そのプロセスでは既定パーサーを使えません。この経路を子で通るのは、親が既定パーサーを初期化する前に `fork()` した場合だけです。
    - [elevated_process.c](../../../prod/libsrc/cplat/runtime/elevated_process.c) の 1030 行: 戻り値を捨てます。この行は `PLATFORM_WINDOWS` の区間 (986 から 1054 行) にあり、Linux の `fork()` の子では通りません。
- **根拠資料**: [shutdown_internal.h](../../../prod/include_internal/cplat/runtime/shutdown_internal.h) の 36 から 50 行 (`cplat_internal_cleanup_register()` の `@retval` は `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_LIMIT_EXCEEDED`、準備の失敗)。
- **各案の振る舞い**:

```c
/* 案 A (推奨): 公開の登録関数と同じく、ロックと once に触れずに拒否する */
int cplat_internal_cleanup_register(cplat_internal_cleanup_fn cleanup)
{
    if (cleanup == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (shutdown_in_forked_child())
    {
        return CPLAT_ERR_UNSUPPORTED; /* argparser の既定パーサーは、この子では使えない */
    }
    /* 現行どおり */
}
```

```c
/* 案 B: 子では登録せずに成功を返す。ロックには触れない */
    if (shutdown_in_forked_child())
    {
        return CPLAT_OK; /* argparser の既定パーサーは子でも使える。登録した後始末は呼ばれない */
    }
```

```c
/* 案 C: 変更しない。子でも prepare_shutdown() と shutdown_lock() を通り、止まるおそれが残る */
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 公開の登録関数と同じく、ロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す (`shutdown_internal.h` の `@retval` に追加する)。
- ➖ B: 子では登録せずに `CPLAT_OK` を返す (argparser の既定パーサーは子でも使える)。
- ➖ C: 変更しない。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:27:33 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 > C 標準と同じ使い勝手 (戻り値による失敗)、公開の登録関数との対称性、子では終了処理のロックに触れないという LADR-001 の原則。  
理由: 案 A は、[Q-002](#q-002-fork-の子での登録と中継の対象の実行の結果) と同じ判定と結果コードを内部の登録にも適用し、子でロックに触れる経路をなくします。argparser の既定パーサーが子で使えなくなるのは、マルチスレッドの親から `fork()` した子に限られます。その子はもともと POSIX の規則により async-signal-safe な操作だけを行えるため、既定パーサーの初期化 (ロックの生成とメモリの確保) はその子で認められる操作ではありません。案 B は、実行されない登録を成功として返すため、戻り値と実際の動作が食い違います。案 C は、BL-002 と同じ停止の経路を残し、最終仕様の受入条件と矛盾します。  
重要な制約: 案 A では、最終仕様の実装の手順と追加するテスト (shutdownTest の子での `CPLAT_ERR_UNSUPPORTED` の確認) に `cplat_internal_cleanup_register()` を加えます。

**Assessment**

推奨の A が選ばれ、補足はありません。[Q-002](#q-002-fork-の子での登録と中継の対象の実行の結果) の決定 (公開の登録 2 関数と中継の対象の実行は、子ではロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す) と同じ判定と結果コードを、内部の `cplat_internal_cleanup_register()` にも適用するもので、矛盾はありません。最終仕様の受入条件 (親の別スレッドが終了処理のロックを保持した状態で `fork()` しても子が停止しない) とも整合します。

呼び出し元は変更しません。`argparser.c` の既定パーサーの初期化は、登録の失敗を既存の経路で扱い (既定パーサー用のロックを破棄して `NULL` にする)、その子では既定パーサーを使えません。`elevated_process.c` の呼び出しは Windows の区間にあり、影響しません。残懸念はありません。

LADR-001 の決定と、最終仕様の `shutdown.c` の実装変更、`shutdown_internal.h` の契約変更、変更対象の一覧、shutdownTest の追加テスト、受入条件へ反映します。

**Related**

[Q-001](#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-002](#q-002-fork-の子での登録と中継の対象の実行の結果)、[Q-003](#q-003-fork-の子で使える-cplat-の関数の範囲)、[Q-006](#q-006-shutdowntest-の-fork-テストの扱い)
