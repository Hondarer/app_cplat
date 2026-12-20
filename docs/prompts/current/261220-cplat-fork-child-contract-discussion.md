<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 11:50:38 JST
最終更新エージェント: agy
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-fork-child-contract-overview.md` (削除あり)
下流文書: `261220-cplat-fork-child-contract-lightadr.md`、`261220-cplat-fork-child-contract-design.md`、`261220-cplat-fork-child-contract-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat の fork 子契約と残課題 検討

## 明確化のための確認項目

### Q-001 account-session 手動検証手順の参照削除範囲

**Status**

未回答

**Question**

`app/cplat/docs/account-session-manual-verification.md` から、個別 app (`service-sample`) への参照をどこまで取り除きますか。

**Context**

- **経緯と背景**: 対策元の残課題一覧 (BL-001) は、689 行にある `service-sample` の README への相対リンクだけを指摘しています。現行の文書を確認すると、689 行以外にも個別 app を直接参照する行が複数あります。
- **根拠資料**:
    - [account-session-manual-verification.md](../../account-session-manual-verification.md) の該当箇所 (21、138、141、144、689–691、709–711、717、732、740、761–763、769、808–810、829–831、843、845 行)
    - [ipc-manual-verification.md](../../ipc-manual-verification.md) (コミット `b51dbc46` で、`process-orchestration-sample` へのリンクを条件の記述へ置き換えた前例)
    - [261212-cplat-defect-suspects-design.md](261212-cplat-defect-suspects-design.md) の「IPC の実機検証手順の参照」(cplat の文書は依存関係の上で他の app を参照しない方針)
    - なお、138 行の `app/cjson`、`app/zlib`、`app/openssl` は `cplat` 自身の依存先であり、個別サンプル app とは性質が異なります。また、[link-policy.md](../../link-policy.md) の 70 行にもリンクではない `service-sample` の言及があります。
- **現状の記述引用**:

```markdown
<!-- 138–144 行 -->
実行時には、`libcplat.dll` と、それが依存する `app/cjson`、`app/zlib`、`app/openssl` の DLL が必要です。`app\service-sample` をビルドすると、これらが `$Repo\app\service-sample\prod\cbin` にそろうため、そこから `.exe` と同じディレクトリへ複製します。

<!-- 689–691 行 -->
`app/service-sample` を、サブコマンドを加えずにそのまま使います。サービスの登録と起動の方法は、[service-sample の README](../../service-sample/prod/src/cmd/service-sample/README.md) に従います。  
ログは、`service-sample` の実行ファイルのディレクトリの `log` ディレクトリに、`service-sample` で始まる名前の `.log` ファイルとして出ます。イベントの種類と OS の通知の対応は、[サービス イベントのタイミング](service-events.md) を参照してください。  
イベントのログの文言は、`app/service-sample/prod/src/cmd/service-sample/service-sample-impl.c` の `on_event` が出します。
```

- **各案の具体例**:

```markdown
<!-- 案 A (推奨): リンク・実装パス・DLL 複製元を含め、検証用サービスの一般表現へ置き換える -->
実行時には、`libcplat.dll` と、それが依存する `app/cjson`、`app/zlib`、`app/openssl` の DLL を `.exe` と同じディレクトリへ配置します (各 `prod/lib` または `prod/bin` から複製します)。

M9 では、cplat のサービス機能を使う検証用サービス (登録・起動・停止・解除ができ、イベント発生時に種別・セッション識別子・ユーザー識別子をログへ出力するもの) を使います。
```

```markdown
<!-- 案 B: 相対リンク (689 行) と実装パス (691 行) だけを外し、コマンド例の service-sample 名は残す -->
`service-sample` を、サブコマンドを加えずにそのまま使います。登録・起動・停止・解除は、この後の Linux と Windows の手順に従います。
ログは、実行ファイルのディレクトリの `log` ディレクトリに、`service-sample` で始まる名前の `.log` ファイルとして出ます。
```

```markdown
<!-- 案 C: 切れる相対リンク (689 行) だけを外す (691 行の実装パスや 138–144 行は残す) -->
`app/service-sample` を、サブコマンドを加えずにそのまま使います。登録と起動の方法は、後の Linux と Windows の手順に従います。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 相対リンク (689 行) と実装パス (691 行) を外し、138–144 行の DLL 複製元と M9・後始末の `service-sample` 記述も一般表現へ置き換える
- [ ] B: 相対リンク (689 行) と実装パス (691 行) だけを外し、コマンド例の `service-sample` 名と 138–144 行は残す
- [ ] C: 切れる相対リンク (689 行) だけを外す
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: cplat の単独配布可能性と文書方針の一貫性  
理由: cplat の文書は依存関係の上で他の app を参照しない方針です。689 行のリンクだけを外しても、691 行の `app/service-sample/.../service-sample-impl.c` や 138–144 行のビルド先参照が残ると、cplat を単独で読んだときに手順が完結しません。一方で、案 A は M9 のコマンド例が具体的な実行ファイル名 (`service-sample`) から一般表現に変わるため、実機検証時に利用者が検証用サービスのバイナリ名を読み替える手間が増えます。

### Q-002 M9 のリンク削除後に補う手順の内容

**Status**

未回答

**Question**

689 行の `service-sample` の README へのリンクを外した後、M9 の冒頭へどの程度の手順・条件を書き足しますか。

**Context**

- **経緯と背景**: BL-001 の推奨対応策は「参照を外し、手順に必要な条件を cplat の文書の中で記述します」です。`app/service-sample/prod/src/cmd/service-sample/README.md` には、ビルド (`make -C app/service-sample`)、サブコマンド (`install` / `uninstall` / `run` / `console`)、ライフサイクル コールバック、登録・起動・停止・解除のコマンド例が書かれています。
- **根拠資料**:
    - [account-session-manual-verification.md](../../account-session-manual-verification.md) の 709–711 行 (Linux 登録・起動)、761–763 行 (Windows 登録・起動)、808–831 行 (停止・解除)
    - [README.md](../../../../service-sample/prod/src/cmd/service-sample/README.md) (参照先の全 82 行)
- **現状の不足**: 登録・起動・停止・解除のコマンド自体はすでに M9 と後始末へ書かれています。README 側にあって M9 に書かれていないのは、ビルド条件と「イベント コールバックで種別・セッション識別子・ユーザー識別子をログ出力する」という検証用サービスの要件だけです。
- **各案の具体例**:

```markdown
<!-- 案 A (推奨): 検証用サービスが満たすべき要件とログ出力の前提を cplat の文書内に書く -->
検証用サービスは、次の条件を満たすものを用意します。
- cplat のサービス機能を使い、OS への登録・起動・停止・解除が行えること
- イベント通知のコールバックで、イベント種別・セッション識別子・判明する場合はユーザー識別子 (`cplat_account_id_to_string()`) をログ ファイルへ出力すること
- 実行ファイルのディレクトリの `log` ディレクトリへログを書き出すこと
```

```markdown
<!-- 案 B: 689 行のリンクと参照文だけを削除し、既存の M9 手順へは追記しない -->
`service-sample` の登録と起動は、後の Linux と Windows の手順に従います。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 検証用サービスが満たすべき要件 (登録・起動・停止・解除、イベント ログの項目、ログ出力先) を M9 に書き足す
- [ ] B: 689 行のリンク文だけを削除し、追記は最小限にとどめる
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: cplat 単独での手順の自己完結性  
理由: [Q-001](#q-001-account-session-手動検証手順の参照削除範囲) の方針と整合し、`ipc-manual-verification.md` で条件を本文に残した前例にも合います。案 B は変更量が最小ですが、検証用サービスが満たすべき要件が文書から読み取れなくなります。

**Related**

[Q-001](#q-001-account-session-手動検証手順の参照削除範囲)

### Q-003 exec しない fork 子での終了処理と中継の支援方針

**Status**

未回答

**Question**

Linux で `exec` せずに `fork()` した子プロセスにおける、終了コールバックの登録し直しと中継の対象の同期実行を、今後も支援しますか。

**Context**

- **経緯と背景**: BL-002 は、`shutdown.c` の排他ロックを別のスレッドが保持している間に `fork()` すると、子プロセスでロックが保持されたままになり、子で登録を呼ぶと停止するおそれがあると指摘しています。今回の依頼では「`exec` しない `fork()` の子で終了処理を登録し直す使い方を支援するか、非対応として契約に明記するか」が中心の判断とされています。
- **根拠資料**:
    - [shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 132 行 (`s_shutdown_lock`)、183–184 行 (`s_relay_lock`、`s_relay_waiters`)、194 行 (`s_relay_active`)、459–466 行 (`cplat_internal_shutdown_relay_begin()`)、741 行 (`shutdown_lock()`)、805・861 行 (専用スレッド経由のロック取得)、1173 行 (`pthread_atfork(NULL, NULL, shutdown_atfork_child)`)、1185–1204 行 (`ensure_signal_worker()`)、1282–1300 行 (`shutdown_atfork_child()`)
    - [sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) の 37–40 行 (`cplat_local_lock`)、981–1012 行 (`cplat_call_once()` のスピン待機)
    - [shutdown.h](../../../prod/include/cplat/runtime/shutdown.h) の 123–128 行 (現行の「子で登録し直すか中継を呼んだ時点で作り直す」契約)
    - [prerequisites.md](../../prerequisites.md) の 76–83 行 (現行の `fork()` した子の契約)
    - [shutdownTest.cc](../../../test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc) の 1252、1282、1334、1368 行 (4 件の `fork()` テスト)
    - [processTest.cc](../../../test/src/libcplatTest/runtime/processTest/processTest.cc) の 4864、4878、4896、4917 行 (4 件の `EXPECT_EXIT` テスト)
- **現行コードで確認した事実**:
    1. `cplat_shutdown_register()` などを一度呼ぶと、`shutdown.c` 自身が専用スレッド (`signal_worker_main`) を起動します。したがって、その後の `fork()` は、利用者がスレッドを作っていなくても **常にマルチスレッド プロセスでの `fork()`** です。
    2. 専用スレッドはシグナル処理時に `invoke_shutdown_request_callbacks_once()` (861 行) と `invoke_shutdown_callbacks_once()` (805 行) を通して `s_shutdown_lock` を取得します。
    3. `cplat_call_once()` は `CPLAT_ONCE_STATE_RUNNING` の間 `sched_yield()` で待ち続けます。`init_shutdown_lock()` や `init_relay()` の実行中に別スレッドが `fork()` すると、子で永久に待機します。
    4. `s_relay_waiters` は親スレッドのスタック上の `cplat_internal_shutdown_relay_waiter` へのポインター一覧であり、子では無効なアドレスを指します。
    5. POSIX は、マルチスレッド プロセスで `fork()` した後 `exec` するまでの子に対し、async-signal-safe な操作以外の呼び出しを保証しません ([fork(3p)](https://pubs.opengroup.org/onlinepubs/9799919799/functions/fork.html))。`cplat_malloc()`、`pthread_create()`、`pthread_mutex_init()` はいずれも対象外です。
    6. 製品コードに、`fork()` したまま `exec` せずに終了処理を登録し直す利用箇所は見当たりません。一方で、`shutdownTest.cc` の 4 テストと `processTest.cc` の `EXPECT_EXIT` 4 テストは、この経路を使っています。
- **各案の振る舞い比較**:

```text
案 A (推奨): 非対応として契約に明記する
- 契約: マルチスレッドで exec しない fork() の子での終了処理登録と中継の同期実行を非対応とする。
- 長所: POSIX の制約と整合し、cplat 単独では防げない他モジュール (malloc など) のロック破綻を抱え込まない。
- 影響: shutdown.h / prerequisites.md / functional-spec/runtime.md の契約変更と、shutdownTest / processTest の見直しが要る。

案 B: 引き続き支援する
- 契約: exec しない fork() の子でも、登録し直しと中継の同期実行を行える現行契約を維持する。
- 長所: shutdownTest と processTest の既存期待を変えにくい。
- 制約: pthread_atfork のロック保護・再初期化、call_once の競合、s_relay_waiters / s_relay_active の破棄をすべて扱う必要があり、POSIX の async-signal-safe 要件と厳密には両立しない。

案 C: シングルスレッドの fork() の子のみ支援する
- 契約: 呼び出し時点で他にスレッドがない場合のみ支援すると明記する。
- 制約: cplat 自身が専用スレッドを持つため、一度終了処理を登録した後は cplat 利用者にとって常にシングルスレッド条件を満たせない。実質的に案 A とほぼ同じになる。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `exec` しないマルチスレッドの `fork()` の子での終了処理の登録し直しと中継の同期実行を非対応として契約に明記する
- [ ] B: `exec` しない `fork()` の子での終了処理の登録し直しと中継の同期実行を引き続き支援する
- [ ] C: シングルスレッドの `fork()` の子のみ支援し、マルチスレッドは非対応として契約に明記する
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 > C 標準と同じ使い勝手 > 世間の事例に近い両 OS 共通の基盤  
理由: cplat が専用スレッドを持つ以上、初回登録後の `fork()` は常にマルチスレッドになります。`shutdown.c` のロックだけを対処しても、`cplat_call_once()` や `cplat_malloc()` など外部・内部のロックと `pthread_create()` の非 async-signal-safe 性が残り、安全性を保証できません。Windows には `fork()` がないため、両 OS 共通の基盤としても `fork()` + `exec` 前提にそろえる方が一貫します。案 A を採用する場合は、[Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)、[Q-008](#q-008-shutdowntest-の既存-fork-テスト-4-件の扱い)、[Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式) で契約・テストへの影響を確定します。

### Q-004 終了処理への pthread_atfork ハンドラー追加

**Status**

未回答

**Question**

`shutdown.c` のロックと初期化フラグに対して、`pthread_atfork()` の準備・親・子ハンドラーを追加しますか。

**Context**

- **経緯と背景**: BL-002 の推奨対応策は「`pthread_atfork` の準備と親のハンドラーでロックを取得と解放し、子のハンドラーでロックを初期化し直す方式を検討します」と記載しています。
- **根拠資料**:
    - [shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 1173 行 (`pthread_atfork(NULL, NULL, shutdown_atfork_child)`)、1185–1268 行 (`ensure_signal_worker()` と `start_signal_worker()`)、1282–1300 行 (`shutdown_atfork_child()`)
    - [sync_internal.h](../../../prod/include_internal/cplat/sync/sync_internal.h) (現在、`cplat_local_lock` を再初期化する内部関数はない)
    - [sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) の 115–138 行 (`pthread_mutex_init(&new_mtx->native, NULL)`)
- **各案のコード比較と制約**:

```c
/* 案 A (推奨): 現行の pthread_atfork(NULL, NULL, shutdown_atfork_child) を維持する */
if (pthread_atfork(NULL, NULL, shutdown_atfork_child) != 0)
{
    s_signal_worker_result = CPLAT_ERR_UNKNOWN;
    return;
}
```

```c
/* 案 B: prepare / parent / child を追加し、ロックを保持・解放・再初期化する */
static void shutdown_atfork_prepare(void)
{
    /* 未初期化の s_shutdown_lock_once / s_relay_once が RUNNING の場合と、
     * ensure_signal_worker() が s_shutdown_lock 保持中に pthread_create() を呼ぶ経路に注意が要る。 */
    lock_if_initialized(&s_shutdown_lock_once, s_shutdown_lock);
    lock_if_initialized(&s_relay_once, s_relay_lock);
}
static void shutdown_atfork_parent(void)
{
    unlock_if_initialized(s_relay_lock);
    unlock_if_initialized(s_shutdown_lock);
}
static void shutdown_atfork_child(void)
{
    /* POSIX では pthread_mutex_init() は async-signal-safe ではなく規格保証外。
     * see: https://man7.org/linux/man-pages/man7/signal-safety.7.html */
    reinit_if_initialized(s_shutdown_lock);
    reinit_if_initialized(s_relay_lock);
    /* 既存の s_signal_ready = 0、eventfd close を続ける */
}
```

- **案 B の重要な制約**: `sync_internal.h` と `sync_linux.c` へ `cplat_local_lock` の内部再初期化関数を追加する必要があります。また、POSIX の規定では `pthread_mutex_init()` は async-signal-safe ではないため、Linux/glibc の挙動に依存した回避策となり、根拠 URL を `see:` 形式でソースに残す必要があります (`AGENTS.md` の規則)。さらに、登録時に `s_shutdown_lock` を保持したまま呼ぶ `start_signal_worker()` 内の `pthread_create()` とのロック順序逆転や、`cplat_call_once()` が `RUNNING` 状態のまま `fork()` された場合のスピンは、単純な `pthread_atfork` だけでは完全に除けません。

```c
/* 案 C: prepare / parent は置かず、子でポインターを NULL 化して次回呼び出し時に再生成する */
/* ただし cplat_call_once() の DONE 状態と旧領域リーク、再生成時の malloc の非安全性が残る。 */
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 準備・親のハンドラーを追加せず、現行の `pthread_atfork(NULL, NULL, shutdown_atfork_child)` を維持する
- [ ] B: `pthread_atfork(prepare, parent, child)` を追加し、`s_shutdown_lock` と `s_relay_lock` を取得・解放・再初期化する
- [ ] C: 準備・親は置かず、子でロックのポインターを初期化する (再生成で逃げる)
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 (async-signal-safe 性の維持とロック順序逆転の回避)  
理由: [Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針) で非対応を明記すれば、`fork()` + `exec` の経路へロック取得や非 async-signal-safe な `pthread_mutex_init()` を持ち込む必要がありません。`Q-003` で案 B (支援継続) を選んだ場合に限り、この質問でも案 B を選択する必要があります。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-005](#q-005-fork-子における中継一覧と待機数の初期化)

### Q-005 fork 子における中継一覧と待機数の初期化

**Status**

未回答

**Question**

`shutdown_atfork_child()` の中で、親プロセスのスレッドに由来する中継状態 (`s_relay_waiters`、`s_relay_active`、`s_relay_pending_signal`) をリセットしますか。

**Context**

- **経緯と背景**: 現行の `shutdown.c` を確認すると、BL-002 が挙げた排他ロック以外にも、次の状態が親から子へ引き継がれます。
- **根拠資料**:
    - [shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 184 行 (`s_relay_waiters`)、194 行 (`s_relay_active`)、200 行 (`s_relay_pending_signal`)、1282–1300 行 (`shutdown_atfork_child()`)
- **現状のリスク**: `s_relay_waiters` は親スレッドのスタック上の `cplat_internal_shutdown_relay_waiter` をつないだ連結リストです。`fork()` の子には親の他スレッドが存在しないため、そのまま子で中継処理を動かすと、存在しないスタック領域を参照する未定義動作になります。また、`s_relay_active` にも親の待機中カウントと `SHUTDOWN_RELAY_DECIDED_BIT` が残ります。
- **各案のコード比較**:

```c
/* 案 A (推奨): shutdown_atfork_child() で不可分の状態と一覧を安全に初期化する */
static void shutdown_atfork_child(void)
{
    /* 既存の s_signal_ready = 0、eventfd close に加えて: */
    cplat_atomic_store_i32(&s_relay_pending_signal, 0, CPLAT_MEMORY_ORDER_SEQ_CST);
    cplat_atomic_store_i32(&s_relay_active, 0, CPLAT_MEMORY_ORDER_SEQ_CST);
    /* s_relay_waiters は fork() 後の子で他スレッドがいない前提で NULL 化するか、不可分ポインター化する */
    s_relay_waiters = NULL;
}
```

```c
/* 案 B: 現行のまま触らない (非対応契約、または Q-006 の呼び出し拒否に委ねる) */
```

- **制約**: 案 A を採る場合、`s_relay_waiters` を `s_relay_lock` の保護外 (`shutdown_atfork_child()`) で書き換える点が問題にならないよう、不可分操作にするか `fork()` 後の単一スレッド文脈であることをコメントで明記する必要があります。また、`Q-006` で子からの呼び出しを拒否するなら、実行時に `s_relay_waiters` が参照される経路自体を塞げます。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `shutdown_atfork_child()` で `s_relay_pending_signal`、`s_relay_active` を 0 にし、`s_relay_waiters` を `NULL` へリセットする
- [ ] B: `s_relay_waiters` などは変更せず、非対応契約および呼び出し拒否 ([Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)) で防御する
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 (ダングリング ポインター参照の防止)  
理由: どの経路から誤って参照されても親スレッドのスタック上の無効なアドレスへ触れないよう、最小限の async-signal-safe なクリアを入れておく方が安全です。`s_relay_waiters` の型変更や不可分操作の要否は最終仕様で確定します。変更量を抑えたい場合は案 B も選べます (ただし `Q-006` で子からの呼び出し拒否を併用しない場合は危険が残ります)。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-004](#q-004-終了処理への-pthread_atfork-ハンドラー追加)、[Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)

### Q-006 終了コールバック登録 API の公開契約と戻り値

**Status**

未回答

**Question**

`cplat_shutdown_register()` および `cplat_shutdown_request_register()` (ならびに `cplat_internal_shutdown_relay_begin()`) の公開契約と ABI をどう定めますか。

**Context**

- **経緯と背景**: 現行の `shutdown.h` は戻り値として `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_OUT_OF_MEMORY`、`CPLAT_ERR_UNKNOWN` だけを定めており、`fork()` した子で登録し直すと専用スレッドを作り直すと記載しています。
- **根拠資料**:
    - [shutdown.h](../../../prod/include/cplat/runtime/shutdown.h) の 123–128 行 (`cplat_shutdown_register`)、150–152 行 (`cplat_shutdown_request_register`)
    - [shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) の 459–466 行 (`cplat_internal_shutdown_relay_begin()`)
    - [coding-guideline.md](../../coding-guideline.md) の「エラー処理と戻り値規約」(`CPLAT_ERR_UNSUPPORTED` = `-3` は「現在のプラットフォームまたは状態での非サポート操作」)
- **重要な事実**: 前述のとおり (`Q-003`)、`shutdown_atfork_child()` が呼ばれる時点で cplat 自身が専用スレッドを作っているため、その `fork()` は必ずマルチスレッドです。`exec` する子ではアドレス空間ごと置き換わるため、子プロセス専用のフラグを立てても `exec` 後の動作には影響しません。
- **各案の ABI・契約比較**:

```c
/* 案 A (推奨): 関数シグネチャは維持し、非対応契約と CPLAT_ERR_UNSUPPORTED 返却を追加する */
/* @return CPLAT_OK、CPLAT_ERR_INVALID_ARGUMENT、CPLAT_ERR_UNSUPPORTED、
 *         CPLAT_ERR_OUT_OF_MEMORY、CPLAT_ERR_UNKNOWN */
/* Linux で exec せずに fork() した子では専用スレッドを作り直さず、
 * ロックに触れずに CPLAT_ERR_UNSUPPORTED を返す。 */
```

```c
/* 案 B: シグネチャと戻り値集合は変えず、非対応の前提条件だけを Doxygen と文書に明記する */
/* 子での呼び出しは未定義動作 (停止や破損の可能性あり) となるため、安全側の検出がない。 */
```

```c
/* 案 C: 現行契約 (子で登録し直せる) を維持する (Q-003 で案 B または C を選んだ場合のみ整合) */
```

```c
/* 案 D: 破壊的変更として、fork() 後の再初期化 API を新設する、またはハンドルベースの API へ刷新する */
/* 例: CPLAT_EXPORT int CPLAT_API cplat_shutdown_reinit_after_fork(void); */
/* Windows には fork() がなく、Linux 固有の概念が公開 API に増える。また POSIX 上の非安全性は残る。 */
```

- **案 A の影響**: 既存の `shutdownTest.cc` と `processTest.cc` の `EXPECT_EXIT` テストが、`exec` しない `fork()` の子から呼び出しを行うと `CPLAT_ERR_UNSUPPORTED` を返すようになります ([Q-008](#q-008-shutdowntest-の既存-fork-テスト-4-件の扱い)、[Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式) と連動)。

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) シグネチャは維持し、非対応を明記したうえで `exec` しない `fork()` の子からの呼び出しに `CPLAT_ERR_UNSUPPORTED` を返す契約を追加する
- [ ] B: シグネチャと戻り値集合は維持し、非対応の前提条件のみ明記する (実行時の検出・拒否はしない)
- [ ] C: 現行契約 (子で登録し直せる) を維持する
- [ ] D: 破壊的変更として `fork()` 後の再初期化 API 新設またはハンドル ベース API へ刷新する
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 安全 > C 標準と同じ使い勝手 > 世間の事例に近い両 OS 共通の基盤  
理由: 案 B は利用者が誤って子で呼び出したときにデッドロックや未定義動作を黙って起こします。案 A は `result.h` 既存の `CPLAT_ERR_UNSUPPORTED` でロック取得前に安全に失敗させられるため、シグネチャを壊さずに安全性を高められます。また、案 D のように Linux 固有の `fork()` 概念を公開関数へ増やす必要もありません。`Q-003` で案 B を選んだ場合は案 C を選ぶ必要があります。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-007](#q-007-機能仕様とチート-シートの同期範囲)、[Q-008](#q-008-shutdowntest-の既存-fork-テスト-4-件の扱い)、[Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式)

### Q-007 機能仕様とチート シートの同期範囲

**Status**

未回答

**Question**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針) や [Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値) で前提条件・非対応範囲・戻り値を変更する場合、`docs/functional-spec/runtime.md` と `docs/api-cheatsheet.md` も同じ変更で更新しますか。

**Context**

- **経緯と背景**: `app/cplat/AGENTS.md` の「公開 API と文書の同期」および「機能の増減と機能仕様の同期」は、公開ヘッダーの契約や利用側の前提条件・適用範囲外を変更したときに、同じ変更で `docs/api-cheatsheet.md` と `docs/functional-spec/` を更新するよう求めています。
- **根拠資料**:
    - [AGENTS.md](../../../AGENTS.md)
    - [runtime.md](../../functional-spec/runtime.md) の 239–245 行 (「終了処理」)、270–316 行 (「適用範囲外」「前提と制約」) — 現在、`fork()` した子の扱いの記載がない
    - [api-cheatsheet.md](../../api-cheatsheet.md) の 1109–1110 行 (`cplat_shutdown_register` と `cplat_shutdown_request_register` の行)
    - [prerequisites.md](../../prerequisites.md) の 76–83 行 (「fork した子プロセス」)
- **リポジトリ規範との整合**: 案 B (`runtime.md` と `api-cheatsheet.md` を更新しない) は、`app/cplat/AGENTS.md` の同期規則に反します。なお、機能仕様には関数名・引数・戻り値を書かず、要件・制約・適用範囲外として記述する規則 ([機能仕様の記載規範](../../../docs/functional-spec-guideline.md)) を守ります。
- **各案の具体例**:

```markdown
<!-- 案 A (推奨): runtime.md の「前提と制約」「適用範囲外」と api-cheatsheet.md を同期する -->
<!-- runtime.md: 「exec を伴わない子プロセス複製後の終了処理と中継の利用」を適用範囲外・前提と制約へ追記 -->
<!-- api-cheatsheet.md: 戻り値や前提が変わる場合に概要表現を一致させる -->
```

```markdown
<!-- 案 B: shutdown.h と prerequisites.md だけを更新する (app/cplat/AGENTS.md の同期規則に違反) -->
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `app/cplat/AGENTS.md` に従い、`docs/functional-spec/runtime.md` と `docs/api-cheatsheet.md` も同じ変更で更新する
- [ ] B: `shutdown.h` と `docs/prerequisites.md` だけを更新し、`runtime.md` と `api-cheatsheet.md` は変更しない
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: リポジトリ固有規範の遵守と正本文書の一貫性  
理由: `app/cplat/AGENTS.md` が公開ヘッダー・機能仕様・チート シートの同時更新を義務付けており、不一致を欠陥と定めているためです。`Q-003` で現行契約を維持し公開契約が変わらない場合は、同期対象の変更は発生しません。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)

### Q-008 shutdownTest の既存 fork テスト 4 件の扱い

**Status**

未回答

**Question**

`shutdownTest.cc` にある既存の `fork()` 子プロセス テスト 4 件をどう扱いますか。

**Context**

- **経緯と背景**: `app/cplat/test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc` には、親で終了処理を登録してから `fork()` し、`exec` せずに子で登録し直しや中継を試す 4 テストがあります。
- **根拠資料**: [shutdownTest.cc](../../../test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc)
    - 1252 行: `test_forked_child_terminates_by_default_without_reregistration` (登録し直さずに既定動作で終了することの確認)
    - 1282 行: `test_forked_child_recreates_worker_on_reregistration` (登録し直しで専用スレッドを作り直すことの確認)
    - 1334 行: `test_forked_child_reregistration_fails_when_worker_creation_fails` (専用スレッド作成失敗時に `CPLAT_ERR_UNKNOWN` になることの確認)
    - 1368 行: `test_forked_child_defers_signal_while_relay_waiter_without_reregistration` (登録し直さずに中継を登録して専用スレッドを作り直すことの確認。WBS 4.8 のコミット `655c53be` で追加)
- **各案の具体例**:

```text
案 A (推奨): 契約変更 (Q-003=A かつ Q-006=A) に合わせてテスト期待を書き換える
- 1252 行: 維持する (既定動作で終了する契約は不変)。
- 1282 / 1334 / 1368 行: 子での登録し直し・中継開始が CPLAT_ERR_UNSUPPORTED を返し、
  専用スレッドを作り直さず既定動作で終了することの確認へ改める。

案 B: 1282 / 1334 / 1368 行の 3 テストを削除する
- 非対応になった振る舞いのテストを残さない。ただし誤呼び出し時の安全な拒否を検証できなくなる。

案 C: 現行の 4 テストをそのまま維持する
- Q-003 で案 B (支援継続) を選んだ場合のみ整合する。Q-003=A と組み合わせると失敗・契約違反になる。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 1252 行を維持し、1282・1334・1368 行の 3 テストを `CPLAT_ERR_UNSUPPORTED` 返却と既定動作終了の確認へ改める
- [ ] B: 1282・1334・1368 行の 3 テストを削除し、1252 行のみ維持する
- [ ] C: 現行の 4 テストをそのまま維持する
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 公開契約と単体テストの一致・安全側の挙動検証  
理由: [Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値) で `CPLAT_ERR_UNSUPPORTED` を返す契約を追加した場合、その拒否経路が正しく動くことをテストで保証する必要があるためです。`Q-003` で案 B を選んだ場合は案 C、`Q-006` で案 B (実行時検出なし) を選んだ場合は案 B が対応します。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)

### Q-009 BL-003 の残課題としての扱い

**Status**

未回答

**Question**

対策元 `261212-cplat-defect-suspects-backlog.md` の BL-003 を、本案件でどう扱いますか。

**Context**

- **経緯と背景**: BL-003 の記載は「`managed_run_sync_returns_canceled_while_parent_termination_is_pending` は子で終了コールバックを登録せずに中継の保留を確かめる。登録し直していない子は既定の動作で終わるため、同じプロセスで先に専用スレッドを作った後に実行すると失敗するはず」と述べています。
- **対策元の記載と現行コードの食い違い (重要な事実)**:
    - 対策元 `backlog.md` の最終更新はコミット `27246bda` (2026-12-12 19:55:20 JST) です。
    - その後の WBS 4.8 (コミット `655c53be`、[261212-cplat-defect-suspects-overview.md](261212-cplat-defect-suspects-overview.md) の 52 行) で、`cplat_internal_shutdown_relay_begin()` (`shutdown.c` 459–466 行) が `ensure_signal_worker()` を呼ぶように修正されました。
    - 同変更により、`shutdown.h` (123–128 行) と `prerequisites.md` (80–83 行) の契約も更新され、`processTest` 78 件が 1 プロセスで成功したと記録されています。
    - したがって、BL-003 に記された前提と失敗見込みは、現行コードではすでに成り立っていません。
- **根拠資料**:
    - [261212-cplat-defect-suspects-backlog.md](261212-cplat-defect-suspects-backlog.md) の BL-003
    - [261212-cplat-defect-suspects-overview.md](261212-cplat-defect-suspects-overview.md) の 52 行
    - [processTest.cc](../../../test/src/libcplatTest/runtime/processTest/processTest.cc) の 4307–4342 行 (`scenario_canceled_while_pending`)、4907–4919 行 (`managed_run_sync_returns_canceled_while_parent_termination_is_pending`)
- **各案の具体例**:

```text
案 A (推奨): 対策元では「対策済み (655c53be で前提解消)」へ状態を更新する
- BL-003 が指摘した不具合・前提ずれ自体は解消済みと整理する。
- Q-003=A による EXPECT_EXIT 4 テストの見直しは Q-010 で独立して決定する。

案 B: BL-003 の推奨対応策どおり、scenario_canceled_while_pending() に説明コメントだけ追記する
- Q-003=B (現行契約維持) なら整合する。Q-003=A かつ Q-006=A ならテスト自体が失敗するため不十分。

案 C: BL-003 の推奨対応策どおり、scenario_canceled_while_pending() で終了コールバックを登録し直す
- 「登録しない子での保留確認」という現行テストの検証意図が変わるうえ、
  Q-003=A かつ Q-006=A では登録し直し自体も CPLAT_ERR_UNSUPPORTED で失敗する。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) WBS 4.8 (`655c53be`) で BL-003 の前提は解消済みとして対策元の状態更新のみを行い、`EXPECT_EXIT` 4 テストの扱いは [Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式) で決める
- [ ] B: `scenario_canceled_while_pending()` に前提のコメントを追記したうえで対策済みにする
- [ ] C: `scenario_canceled_while_pending()` に終了コールバックの登録し直しを追加する
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 事実との整合と論点の分離  
理由: 対策元の記述が `655c53be` より前の状態のまま残っていることが食い違いの要因です。旧来の前提でテストだけをいじるのではなく、まず BL-003 の状態を事実どおり整理し、[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針) の新しい契約判断に伴う `EXPECT_EXIT` テストの変更要否は [Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式) で切り分けて扱う方が見通しが良くなります。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式)

### Q-010 processTest の EXPECT_EXIT 4 テストの実行方式

**Status**

未回答

**Question**

`processTest.cc` で `EXPECT_EXIT` (`fork()` 後に `exec` しない子プロセス実行) を使う 4 テストの実行方式をどうしますか。

**Context**

- **経緯と背景**: `processTest.cc` には、`EXPECT_EXIT` の中で `cplat_shutdown_register()` / `cplat_shutdown_request_register()` または中継の対象の `cplat_process_run_sync()` を呼ぶテストが 4 件あります。
- **根拠資料**: [processTest.cc](../../../test/src/libcplatTest/runtime/processTest/processTest.cc)
    - 4864 行: `managed_run_sync_relays_shutdown_request_and_parent_continues`
    - 4878 行: `plain_run_sync_does_not_relay_shutdown_request`
    - 4896 行: `managed_run_sync_defers_parent_termination_until_children_end`
    - 4917 行: `managed_run_sync_returns_canceled_while_parent_termination_is_pending`
- **影響**: [Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針) で案 A (非対応) かつ [Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値) で案 A (`CPLAT_ERR_UNSUPPORTED` 返却) を採用した場合、先に同じプロセス内で専用スレッドが作られていると、`EXPECT_EXIT` の子プロセス内の呼び出しが `CPLAT_ERR_UNSUPPORTED` を返して 4 テストすべてが失敗します (1 テスト 1 プロセスで動けば成功しますが、Google Test の `--gtest_filter` なし単一プロセス実行では失敗します)。
- **各案の具体例**:

```text
案 A (推奨): 4 テストを、exec を伴う子プロセス起動へ改める
- 例: テスト バイナリ自身を特定のフラグまたは環境変数付きで fork() + exec() し、
  新しいアドレス空間で各シナリオ (scenario_*) を実行して終了状態と標準エラー出力を検証する。
- 長所: 単一プロセス実行でも常に正しく動き、非対応契約 (exec しない fork 子は使わない) に自ら準拠する。
- 制約: processTest.cc 内のテスト補助関数の修正が必要 (新規バイナリの追加は不要)。

案 B: 現行の EXPECT_EXIT を維持し、1 テスト 1 プロセスで動かす前提をコメントで明記する
- 制約: Q-003=A かつ Q-006=A の下で単一プロセス全件実行を行うと失敗する。

案 C: 現行の EXPECT_EXIT を変更しない
- Q-003=B (現行契約維持) の場合のみ整合する。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 4 テストを、テスト バイナリ自身の `fork()` + `exec()` (新しいアドレス空間) で各シナリオを動かす形へ改める
- [ ] B: 現行の `EXPECT_EXIT` を維持し、1 テスト 1 プロセス前提のコメントを明記する
- [ ] C: 現行の `EXPECT_EXIT` を変更しない
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 契約への自己準拠と実行方式への非依存性  
理由: 製品が `exec` しないマルチスレッドの `fork()` の子を非対応にするなら、テスト自身も `exec` を伴う起動へそろえるべきです。これにより、testfw の実行方式や将来の変更に依存しなくなります。一方で、`Q-003` で案 B (現行契約維持) を選んだ場合は案 C で問題ありません。

**Related**

[Q-003](#q-003-exec-しない-fork-子での終了処理と中継の支援方針)、[Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)、[Q-009](#q-009-bl-003-の残課題としての扱い)

### Q-011 BL-004 の残課題としての扱い

**Status**

未回答

**Question**

`framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-*` の実施状況を踏まえ、対策元 `261212-cplat-defect-suspects-backlog.md` の BL-004 を本案件でどう扱いますか。

**Context**

- **経緯と背景**: BL-004 は、mock の破棄側で別スレッドが破棄中の mock を呼ぶ競合が残っているとして、`ipcClientTest` 7 か所、`ipcServerTest` 17 か所、ほか 14 本のテストについて見直しを求めていました。
- **対策済みかどうかの検証結果 (事実)**:
    1. `261217-testfw-mock-teardown-race` は、`framework/testfw/include/mock_instance.h` に `MockCall` ガード (`TESTFW_MOCK_ACQUIRE` / `TESTFW_MOCK_DISPATCH`)、順序一貫 (`seq_cst`) の読み書き、および `unregisterMockInstance()` での最大 10 秒の待ち (`drainMockCalls`) を導入済みです (`7ed7877`、`2edf2a8`)。
    2. `app/cplat` を含む全 mock の呼び出し口が移行済みです (cplat はコミット `b29b11f4`)。
    3. `ipcClientTest.cc` の 7 か所 (381、404、754、779、804、832、1036 行) は、いずれも `stop_server()` を先に呼んでサーバーを停止・破棄してから `NiceMock<Mock_cplat>` を生成する形へ修正済みです。16 並列 × `--gtest_repeat=4000` (計 64,000 回) で異常終了 0 件と記録されています。
    4. `ipcServerTest.cc` の 17 か所を全件確認したところ、10 か所 (281、304、333、362、391、680、706、735、764、833 行) はサーバーを起動しておらず、残る 7 か所 (428、478、797、859、909、972、1038 行) もすべて `cplat_ipc_server_start()` より前に `mock_cplat` を生成し、`mock_cplat` のデストラクターより前に `cplat_ipc_server_dispose()` を呼んでいます。
    5. `261217-testfw-mock-teardown-race` の WBS 4.5 (WSL と Windows の全体テスト) で、待ちの上限超過の報告は 0 件でした。
    6. **未完了の項目 (事実)**: 同案件は WBS 4.6 (一時的な切り替え除去後の CI 確認) が要注意 (`⚠️`)、WBS 5.1 (第 3 ゲート) が他案件との一括提示待ち (`🔁️`) であり、まだ最終承認されていません。
    7. **件数の食い違い (事実)**: BL-004 は「mock とスレッドを併用するテストはほかに 14 本」と記していますが、現在の `app/cplat/test/src/` で `Mock_cplat` とスレッド関連記述を併用するのは計 14 ファイル (`ipcClientTest.cc` と `ipcServerTest.cc` を除く他 12 ファイル)、任意の `Mock_*` とスレッド関連記述を併用するのは計 18 ファイル (同 2 ファイルを除く他 16 ファイル) です。
- **根拠資料**:
    - [261217-testfw-mock-teardown-race-design.md](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-design.md)
    - [261217-testfw-mock-teardown-race-overview.md](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md) (WBS 4.1 から 5.2)
    - [mock_instance.h](../../../../../framework/testfw/include/mock_instance.h)
    - [ipcClientTest.cc](../../../test/src/libcplat_ipcTest/ipcClientTest/ipcClientTest.cc)、[ipcServerTest.cc](../../../test/src/libcplat_ipcTest/ipcServerTest/ipcServerTest.cc)
- **各案の具体例**:

```text
案 A (推奨): 実質的に対策済みとして、対策元 backlog.md の状態更新のみを行う
- 状態: 対策済み (261217-testfw-mock-teardown-race で対策。同案件の CI・第 3 ゲート承認待ち)
- 本案件での追加コード変更なし。

案 B: 他 12 ファイル (Mock_cplat 併用) / 16 ファイル (全 Mock_* 併用) も本案件で個別精査する
- 失敗注入を別スレッドが消費する競合や寿命の並びまで点検する。調査と修正の工数が増える。

案 C: 261217-testfw-mock-teardown-race の第 3 ゲート承認まで BL-004 を未着手のまま保留する
- 対策元の記録が古いまま残る。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) `261217-testfw-mock-teardown-race` で実質的に対策済みとし、本案件では対策元 `backlog.md` の状態更新のみを行う
- [ ] B: 他の 12 ファイル (`Mock_cplat` 併用) または 16 ファイル (全 `Mock_*` 併用) を本案件で個別精査する
- [ ] C: `261217-testfw-mock-teardown-race` の第 3 ゲート承認まで BL-004 を未着手のまま保留する
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 重複作業の回避と事実に基づく状態管理  
理由: 破棄側の競合という BL-004 の主問題は、testfw の共通ガードと破棄待ちによって根本から解消され、`ipcClientTest` の 7 か所と `ipcServerTest` の 17 か所にも残存問題はありませんでした。`261217-testfw-mock-teardown-race` の未完了事項 (CI 確認と第 3 ゲート) を明記したうえで状態更新する方が合理的です。なお、案 B の失敗注入の消費競合まで追う場合は、本案件と分けて精査する選択肢もあります。

### Q-012 テスト手順文書への mock 寿命ルール追記

**Status**

未回答

**Question**

`framework/testfw/docs/how-to-test.md` または `how-to-mock.md` に、スレッド実行中の mock の生成・破棄に関するルールを本案件で追記しますか。

**Context**

- **経緯と背景**: BL-004 の推奨対応策は「バックグラウンドのスレッドが mock 経由の関数を呼んでいる間は、mock を生成も破棄もしない規則を testfw の文書に書く」でした。
- **根拠資料と既存方針との矛盾**:
    - [261217-testfw-mock-teardown-race-design.md](../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-design.md) の 15 行は「テストを書く人が、スレッドと mock の寿命の関係を意識せずに済むことを目的とします」と明記しています。
    - [how-to-mock.md](../../../../../framework/testfw/docs/how-to-mock.md) の 207–288 行 (コミット `5333850`) にはすでに、ガードの仕組み・破棄の待ちと 10 秒上限・上限超過時にスレッドを止める直し方が記載されています。
    - 一方、`mockInstanceCount` は非原子のままであり、「mock の生成と破棄はテストの本体のスレッドだけが行う」前提 (`design.md` 43 行) と「失敗注入を使う場合は競合する別スレッドを先に止める」指針は、`how-to-mock.md` / `how-to-test.md` に明文化されていません。
    - **矛盾の明示**: 案 B の「バックグラウンド スレッドが動いている間は mock を生成も破棄もしない」という一律の禁止規則は、`261217-testfw-mock-teardown-race` が確立した設計目的と矛盾します。
- **各案の具体例**:

```text
案 A (推奨): 現行の how-to-mock.md を維持し、本案件では testfw の文書を変更しない
- app/cplat 単独の案件として変更範囲を閉じる。

案 B: 一律の「スレッド稼働中の生成・破棄禁止」を how-to-test.md に追記する
- 261217-testfw-mock-teardown-race の設計目的と矛盾し、testfw への変更が発生する。

案 C: 「生成・破棄はテスト本体のスレッドだけが行う」「失敗注入時は競合するスレッドを先に止める」のみを how-to-mock.md に追記する
- 既存方針と矛盾せず補足できるが、testfw リポジトリへの変更を伴う。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 本案件では `framework/testfw` の文書を変更せず、現行の `how-to-mock.md` の記述を維持する
- [ ] B: 一律の「スレッド稼働中の mock 生成・破棄禁止」を `how-to-test.md` に追記する
- [ ] C: 「生成・破棄はテスト本体のスレッドだけが行う」「失敗注入時は競合するスレッドを先に止める」のみを `how-to-mock.md` に追記する
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 設計方針の一貫性と変更範囲の抑制  
理由: 案 B は直近の `261217-testfw-mock-teardown-race` の設計目的と直接矛盾するため避けるべきです。案 C の補足は有益ですが、`framework/testfw` への変更が必要で本案件 (`app/cplat`) の範囲を広げるため、必要であれば別案件または `261217-testfw-mock-teardown-race` の第 3 ゲートで扱う方が適切です。

**Related**

[Q-011](#q-011-bl-004-の残課題としての扱い)

### Q-013 変更後の検証対象 OS とテスト範囲

**Status**

未回答

**Question**

本案件の実装・文書更新の後に、どの OS とテスト範囲を局所検証の対象にしますか。

**Context**

- **経緯と背景**: BL-001 は文書のみ、BL-002 と BL-003 は `#if defined(PLATFORM_LINUX)` 配下の実装・テストが中心ですが、公開ヘッダー (`shutdown.h`) や共通文書 (`runtime.md`、`api-cheatsheet.md`) は両 OS にまたがります。
- **根拠資料**: ルートの [AGENTS.md](../../../../../AGENTS.md) (Linux/GCC と Windows/MSVC の双方で動作する構成の維持、変更を含む最も狭いディレクトリでの `make` と `make test`、`.warn` と `text_style_jp.py` の確認)
- **各案の具体例**:

```text
案 A (推奨): Linux の局所検証に加え、公開ヘッダーや共通コードを変更する場合は Windows でも確認する
- Linux: 変更したディレクトリ (shutdownTest、processTest、およびシグネチャ/戻り値契約が変わる場合は exportTest) で make / make test と .warn 確認。
- 文書: 変更した Markdown ファイルごとに text_style_jp.py --dry-run / --in-place を実行。
- Windows: shutdown.h や sync_internal.h など共通ファイルに変更がある場合に make / make test を確認する (Linux 専用節と文書のみなら不要)。

案 B: Linux の局所検証と Markdown 整形のみ実施し、Windows は CI に委ねる
- リポジトリ規範の「変更影響範囲の局所検証」に対し、Windows 側の確認が手元で抜ける。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) Linux で対象範囲の局所 `make`・`make test`・`.warn`・`text_style_jp.py` を実施し、共通ヘッダーまたは共通コードに変更がある場合は Windows でも確認する
- [ ] B: Linux の局所検証と `text_style_jp.py` のみ実施し、Windows は CI に委ねる
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: リポジトリ規範の遵守と両 OS 整合性の確保  
理由: 公開ヘッダー (`shutdown.h`) や `sync_internal.h` に変更が入る場合は、Windows/MSVC でのコンパイル・警告・エクスポート テストへの影響を事前に確認する必要があるためです。文書のみ・Linux 節のみの変更なら Windows 確認を省き、余計なコストを抑えます。

**Related**

[Q-004](#q-004-終了処理への-pthread_atfork-ハンドラー追加)、[Q-006](#q-006-終了コールバック登録-api-の公開契約と戻り値)、[Q-008](#q-008-shutdowntest-の既存-fork-テスト-4-件の扱い)、[Q-010](#q-010-processtest-の-expect_exit-4-テストの実行方式)、[Q-012](#q-012-テスト手順文書への-mock-寿命ルール追記)

### Q-014 対策元の残課題一覧の更新時期

**Status**

未回答

**Question**

対策元 `app/cplat/docs/prompts/current/261212-cplat-defect-suspects-backlog.md` (BL-001 から BL-004) の状態と経緯を、どのタイミングで更新しますか。

**Context**

- **経緯と背景**: 今回の版 1 作成では、依頼の制約により対策元 `backlog.md` を編集していません。一方、`agree-before-implement` スキルは「過去の `backlog.md` を継続作業で対策する場合」として、案件開始時・検討設計時・実装検証時・整理時の 4 段階更新手順を定めています。
- **補足**: BL-001 から BL-004 の全 4 件が閉じた後の `docs/prompts/past/` への移動は Git 操作を伴うため、本案件の書き込み範囲外とし、別途個別指示を受けて行います (`261211-remaining-backlog-plan-design.md` の方針とも整合)。
- **各案の具体例**:

```text
案 A (推奨): スキルの 4 段階手順に合わせ、第 1 ゲート通過後の検討・設計時から随時更新する
- 第 1 ゲート通過後: 下流文書へ本案件を追記し、状態を「検討中 / 対応中」(BL-003・BL-004 は方針どおり更新) にする。
- 実装・検証完了時: 各項目を「対応済み / 対策済み」に更新し、対処内容と確認結果を追記する。
- 第 3 ゲート前: 4 件すべての最終状態を確認する。

案 B: 第 3 ゲート前 (全作業完了後) にまとめて 1 回だけ最終状態を更新する
- スキルの 4 段階更新には沿わないが、対策元ファイルを触る回数を最小にできる。
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) スキルの 4 段階手順に合わせ、第 1 ゲート通過後の設計時から随時更新する (今回は制約どおり未更新のまま維持)
- [ ] B: 第 3 ゲート前 (全作業完了後) にまとめて 1 回だけ最終状態を更新する
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: `agree-before-implement` スキル手順の遵守と途中中断時の追跡可能性  
理由: 今回は版 1 の 2 ファイル作成のみ許可されているため未更新としますが、以降の段階では対策元の状態を随時更新することで、別セッションや別エージェントが再開したときに進行状況と根拠を正しく追えます。

**Related**

[Q-009](#q-009-bl-003-の残課題としての扱い)、[Q-011](#q-011-bl-004-の残課題としての扱い)
