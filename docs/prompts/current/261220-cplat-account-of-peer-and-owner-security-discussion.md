<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-24 19:04:44 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-of-peer-and-owner-security-overview.md` (削除あり)
下流文書: `261220-cplat-account-of-peer-and-owner-security-lightadr.md`、`261220-cplat-account-of-peer-and-owner-security-design.md`、`261220-cplat-account-of-peer-and-owner-security-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 他プロセス・接続相手アカウントと所有者属性 検討

## 明確化のための確認項目

パスは、断りがない限り `app/cplat/` からの相対パスです。  
行番号は 2026-12-20 12:30 JST の作業ツリーで確かめた値です。  
対策元は `app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` で、以下では「対策元」と書きます。  
「調査役」は、推奨の確度を上げるために独立した見立てを求めた読み取り専用のエージェント (Fable) です。  
並行する案件 `261220-cplat-ipc-test-completion` (BL-013、BL-017) とは 1 つの最終像で整合させています。両案件にまたがる判断のうち、セキュリティ契約の層、トランスポートの構成、BL-020 はこの文書の Q に置き、Windows 専用ソースの条件網羅の判定と mock の構成は `261220-cplat-ipc-test-completion-discussion.md` の Q に置きます。

最初の 2 問 ([Q-001](#q-001-セキュリティ契約を所有する層)、[Q-002](#q-002-windows-のトランスポートの構成)) で最終像の全体を決め、以降の Q はその細部です。

### Q-001 セキュリティ契約を所有する層

**Status**

解決済み

**Question**

「資源を作るときに実行ユーザーだけに許し、接続したときに相手が同じユーザーであることを確かめる」というセキュリティの契約を、cplat パッケージのどの層が所有しますか。

**Context**

- **問題の本質**: BL-002 と BL-003 は「公開関数がない」という症状です。本質は、上の 1 つの契約に所有者となる層がなく、呼び出し側ごとに再実装されていることです。`libcplat_ipc` は `libcplat` の公開 API だけを使える別の DLL (ユーザーの決定。対策元の案件の LADR-006) のため、`libcplat` の内部の実装を使えず、もう 1 つ実装を持っています。
- **重複の実態** (現在のユーザーの `TokenUser` の読み取りと、所有者限定の DACL の構築):

| 箇所 | 処理 | 許可の契約 |
| --- | --- | --- |
| `prod/libsrc/cplat/account/account_windows.c` 303 行 | トークンから識別子 (公開関数の実装) | - |
| `prod/libsrc/cplat/account/account_token_windows.c` 222 行 | トークンから識別子 | - |
| `prod/libsrc/cplat/crt/file.c` 771〜873 行 | `TokenUser` の読み取り、SDDL | 実行ユーザー、`SY`、`BA` に `FA` (`CPLAT_FILE_OPEN_OWNER_ONLY`) |
| `prod/libsrc/cplat/runtime/elevated_process.c` 1750〜1805 行 | `TokenUser` の読み取り、バイナリの ACL | `SY` に `GA`、`BA` に書き込み、実行ユーザーに `GA` |
| `prod/libsrc/cplat/runtime/process.c` 3099 行 | `TokenUser` の読み取り | - |
| `prod/libsrc/cplat/trace/backends/eventlog/trace_eventlog.c` 615 行 | `TokenUser` の読み取り | - |
| `prod/libsrc/cplat_ipc/ipc_win_security.c` 48〜192 行 | `TokenUser` の読み取り、SDDL、PID からの比較 | 実行ユーザーに `GA` (パイプは `SY` も) |

- **OS 間の非対称**: Linux は接続から相手の uid を直接得ます (`ipc_transport_unix_linux.c` 1007〜1020 行の `SO_PEERCRED`)。Windows は 2 経路とも「接続 → PID → プロセス → トークン」です (`ipc_transport_pipe_windows.c` 403〜410 行、`ipc_transport_unix_windows.c` 1138〜1161 行)。PID を得てから `OpenProcess` するまでに相手が終了し、PID が再利用される隙があります (`ipc_win_security.c` 152 行)。
- **既存の対称な前例**: `prod/include/cplat/crt/file.h` 57〜65 行の `CPLAT_FILE_OPEN_OWNER_ONLY` は、生成する関数の指定として所有者限定を表し、Linux はモード 0600、Windows は DACL で作り、作成後に読み直して確かめます。利用側は OS の型も解放の手段も扱いません。
- **BL-017 との関係**: 同じ契約を Windows 専用の 3 ファイル (計 3,066 行) に持つため、Linux で計測できない条件が増えています。契約を `libcplat` へ移すと、`cplat_ipc` の Windows 専用の行が減ります (判定の規範は `261220-cplat-ipc-test-completion-discussion.md` の Q-001)。
- **各案の最終像**:

```text
案 A (推奨): libcplat が契約を所有し、cplat_ipc は公開 API を組み合わせるだけにする
  libcplat
    prod/include_internal/cplat/account/security_windows.h   (内部: トークン→識別子、現在のユーザーの SID、
                                                               DACL の構築。上の 7 か所をここへ寄せる)
    公開: 接続相手のアカウントを返す関数 (Q-003、Q-004)
    公開: 生成する関数の「所有者限定」の指定 (Q-005。file.h の CPLAT_FILE_OPEN_OWNER_ONLY と同じ形)
  libcplat_ipc
    ipc_win_security.c と include_internal/cplat_ipc/ipc_win_security.h を削除する
    相手の確認は「接続相手の識別子 == cplat_account_get_current() の識別子」(cplat_account_id_equals) の
    OS に依存しない比較になり、Linux で条件網羅を計測できる共有のコードへ移る
```

```c
/* 案 A の cplat_ipc の相手の確認 (トランスポートの種類によらず同じ形) */
cplat_account_id self;
cplat_account_id peer;
rc = cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &self, detail_out);
/* ... 接続相手の関数 (Q-003) で peer を得る ... */
if (!cplat_account_id_equals(&self, &peer)) { return CPLAT_ERR_PERMISSION_DENIED; }
```

```text
案 B: 旧版の推奨 (公開関数を足し、cplat_ipc の構造は変えない)
  libcplat に cplat_account_get_process(uint32_t pid, ...) と Windows 専用の不透明オブジェクト
  cplat_owner_security (LPSECURITY_ATTRIBUTES を返す) を足す。libcplat の内部の重複 (file.c、
  elevated_process.c) は残る。PID の隙は公開関数の契約として固定される。
案 C: 公開 API を足さず、cplat_ipc の内部で OS ごとのモジュールに対称に整理する。
  libcplat と libcplat_ipc の重複は残る。
案 D: libcplat_ipc を libcplat に戻し、内部の関数を共有する (LADR-006 の DLL の分離を撤回する)。
```

- **調査役の見立て**: 案 A の方向 (確度は中から高)。PID を引数に取る公開関数と `LPSECURITY_ATTRIBUTES` を返す公開オブジェクトは作らず、接続相手の関数と所有者限定を指定できる生成関数だけを公開する形を推奨しています。旧版の推奨 (案 B) とはこの 2 点で食い違います。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `libcplat` が契約を所有し、内部の単一の実装へ重複を寄せ、接続相手の関数と所有者限定の生成だけを公開する。`cplat_ipc` は公開 API の組み合わせだけにし、`ipc_win_security.c` を削除する。
- ➖ B: `cplat_account_get_process` と Windows 専用の `cplat_owner_security` を公開し、`cplat_ipc` と `libcplat` の内部の構造は変えない。
- ➖ C: 公開 API を足さず、`cplat_ipc` の内部で対称に整理する。
- ➖ D: `libcplat_ipc` を `libcplat` に戻す。
- ➖ E: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: cplat の API 設計の優先順位 (安全 > C 標準と同じ使い勝手 > 世間の事例に近い両 OS 共通の基盤) と、契約の実装を 1 か所にすること  
理由: 契約の実装が 1 か所になり、7 か所の重複と 3 種類の DACL の契約の差 ([Q-006](#q-006-所有者限定の-dacl-の許可対象)) を同時に解消できます。公開面は `CPLAT_FILE_OPEN_OWNER_ONLY` と同じ「生成の指定」と「接続から相手を得る」の 2 種類で、どちらも OS の型を出さず両 OS で同じ意味です。B は PID の隙を公開の契約に固定し、`LocalFree` などの OS の寿命管理を利用側へ出します。C は `libcplat` の重複を残します。D は DLL の分離というユーザーの決定を覆します。  
重要な制約: A は `libcplat` と `libcplat_ipc` の両方を変える破壊的な変更です (`libcplat_ipc` の公開 API は変えません)。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-002](#q-002-windows-のトランスポートの構成)、[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-005](#q-005-所有者限定の公開の形)、[Q-009](#q-009-libcplat-の内部の重複の移行範囲)、`261220-cplat-ipc-test-completion-discussion.md` の Q-001

### Q-002 Windows のトランスポートの構成

**Status**

解決済み

**Question**

`cplat_ipc` の Windows のトランスポートを、どの構成にしますか。

**Context**

- **現状**: Windows は Unix ドメイン ソケット (既定) と名前付きパイプの 2 つを持ち、`cplat_ipc_endpoint` の `backend` で選びます (`prod/include/cplat/ipc/ipc.h` 92〜97 行。要件 `CPLAT-IPC-COMP-002`)。Linux は Unix ドメイン ソケット (抽象名前空間) だけで、名前付きパイプを指定すると `CPLAT_ERR_UNSUPPORTED` です。
- **Windows の Unix ドメイン ソケットに固有の負担** (`ipc_transport_unix_windows.c`、1,481 行):
    - 相手の PID を、Microsoft の公式文書に記載のない `SIO_AF_UNIX_GETPEERPID` で得ています (1143〜1146 行のコメント)。
    - ソケット ファイルの残骸の確認と削除 (1184〜1258 行) と、二重起動を排他する名前付きミューテックス (1364〜1425 行) を持ちます。ミューテックスは `Global\` に SID とアドレスのハッシュで名前を作るため、他のユーザーが先に同じ名前を作ると起動を妨害できます (336 行のコメント)。
    - Windows 10 1903 以降が必要です (`docs/functional-spec/ipc.md` 109 行)。
- **既定を決めた計測** (`docs/ipc-manual-verification.md` 84〜112 行): 持続接続では両者がほぼ同じで (256 [byte]、1 接続で p50 74.3 [us] と 82.8 [us])、1 回ごとの接続では名前付きパイプが速い (同条件で 299.8 [us] と 145.3 [us]) という結果です。既定は持続接続の 2 条件の p50 で `AF_UNIX` に決まりました。
- **名前付きパイプの性質**: 文書化された API だけで構成できます。サーバーは `ImpersonateNamedPipeClient` で相手のトークンを PID を経ずに得られます (クライアントは `SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION` で接続済み、`ipc_transport_pipe_windows.c` 360 行)。`FILE_FLAG_FIRST_PIPE_INSTANCE` で二重起動を排他でき、ファイルの残骸もありません。
- **統合の前提 (調査役の確認)**: 2 つの Unix ドメイン ソケットのトランスポートは静的関数の構成がほぼ同じで (`ipc_transport_unix_linux.c` 122〜274 行と `ipc_transport_unix_windows.c` 139〜354 行)、`libcplat` の `net` も Linux は `poll`、Windows は `WSAPoll` です。ただし、`net` の上で 1 本へまとめるには、待機の上限 (`CPLAT_SOCKET_WAIT_MAX` は 16、`prod/include/cplat/net/socket.h` 54 行。IPC の既定は 128 接続)、IPv4 に固定したアドレス、Windows のソケット ファイルの残骸の扱いの 3 点を `libcplat` 側で先に解く必要があります。
- **各案の最終像**:

```text
案 A: 現行の 2 つを維持する (Windows の既定は AF_UNIX)。
      Windows 専用: ipc_transport_unix_windows.c (1,481 行) + ipc_transport_pipe_windows.c (1,353 行)
案 B (推奨): 各 OS は文書化された固有の 1 つだけを使う。Linux は Unix ドメイン ソケット、Windows は名前付きパイプ。
      ipc_transport_unix_windows.c、二重起動のミューテックス、SIO_AF_UNIX_GETPEERPID を削除する。
      cplat_ipc_endpoint の backend と cplat_ipc_backend を削除する (利用側の指定は不要になる)。
      Windows 専用: ipc_transport_pipe_windows.c だけ
案 C: net にローカルのストリーム ソケットを加え、Unix ドメイン ソケットのトランスポートを OS に依存しない 1 本へ統合する。
      前提の 3 点を解く net の案件を先に行う。Windows 専用: ipc_transport_pipe_windows.c と net の Windows 実装
```

- **案 B の利用側への影響**: `backend` を指定しているのは `app/process-orchestration-sample` のテスト (`orchestratorClientTest.cc` 218、224、395、472、971 行、`orchestrationE2ETest.cc` 189、358 行) です。
- **調査役の見立て**: 安全を最優先にするなら、Windows の既定を名前付きパイプにするか `AF_UNIX` を廃止する案も簡素化の候補だが、性能の計測で決めた要件の見直しになるため所有者の判断が要る、という見立てです。案 C は前提の 3 点がそろうまで成立しないとしています。

**Answer**

選択方式: 単一選択

- ➖ A: 現行の 2 つのトランスポートと `backend` の選択を維持する。
- ✅ B: (推奨) 各 OS は固有の 1 つだけにする (Linux は Unix ドメイン ソケット、Windows は名前付きパイプ)。Windows の Unix ドメイン ソケットと `backend` を削除し、要件 `CPLAT-IPC-COMP-002` を改める。
- ➖ C: `net` にローカルのストリーム ソケットを加える案件を先に行い、Unix ドメイン ソケットのトランスポートを 1 本へ統合する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: B  
優先した基準: 安全 (公式文書にない ioctl に依存しない、相手の確認で PID を経ない) と、最終像の簡素さ  
理由: B は Windows 専用のコードを 1,481 行減らし、ミューテックス、残骸の処理、公開されていない ioctl、利用側の `backend` の選択をまとめて消します。両 OS とも「その OS が文書化した固有の機構を 1 つ使い、両側が相手を確かめる」という同じ形になります。計測では持続接続の差は小さく、1 回ごとの接続では名前付きパイプが速いため、性能の損失は限られます。C は理想に近いものの、`net` の 3 つの前提を解く別の大きな案件が先に要り、Windows のソケット ファイルの扱いも `libcplat` に残ります。  
重要な制約: B は `libcplat_ipc` の公開型の破壊的な変更と要件の変更です。過去に計測で決めた既定を覆すため、ユーザーの判断を求めます。A を選ぶ場合は、[Q-007](#q-007-windows-の二重起動の排他の方式) で二重起動の排他を見直します。

**Assessment**

B を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-セキュリティ契約を所有する層)、[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-007](#q-007-windows-の二重起動の排他の方式)、`261220-cplat-ipc-test-completion-discussion.md` の Q-002、[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他)

### Q-003 接続相手のアカウントを得る公開関数の基準

**Status**

解決済み

**Question**

接続相手のアカウントを得る公開関数は、何を基準に相手を指定しますか。

**Context**

- **経緯と背景**: 対策元の BL-002 は「PID を指定した取得」と「ソケットの接続相手の取得」の 2 つを挙げています。旧版は PID を受け取る `cplat_account_get_process(uint32_t pid, ...)` を推奨していました。
- **安全の観点**: PID による指定は、PID の取得から参照までの間に相手が終了し、同じ PID が別のユーザーのプロセスへ再利用される競合を契約に含みます。Linux でも `/proc/<pid>` の参照になり、`SO_PEERCRED` が接続の時点で記録した資格を使う利点を捨てます。接続のハンドルを基準にすれば、Linux は `SO_PEERCRED`、Windows の名前付きパイプは `ImpersonateNamedPipeClient` (サーバー側) で、PID を経ずに相手を得られます。
- **PID だけが使える利用者**: リポジトリの中で他のプロセスのアカウントを求める箇所は `cplat_ipc` の 3 か所だけです。`runtime/elevated_process.c` 1918 行は PID そのものの一致を確かめる処理で、アカウントを求めていません。
- **各案の具体例** (配置は [Q-004](#q-004-接続相手の関数と所有者限定の生成の配置)):

```c
/* 案 A (推奨): 接続のハンドルを基準にする。PID を引数に取る公開関数は作らない。 */
/**
 *  @brief  接続済みのローカル ソケットの相手のユーザーまたはグループの識別子を取得します。
 *  Linux: SO_PEERCRED が接続の時点で記録した実効 uid / gid。
 *  @return CPLAT_OK、CPLAT_ERR_INVALID_ARGUMENT、CPLAT_ERR_UNSUPPORTED (ローカル ソケットでない) など。
 */
CPLAT_EXPORT int CPLAT_API cplat_socket_get_peer_account(cplat_socket sock, cplat_account_kind kind,
                                                         cplat_account_id *id_out, cplat_error *detail_out);

/* Windows 専用: 名前付きパイプの相手。サーバーは ImpersonateNamedPipeClient でトークンを得る。
 * クライアントは GetNamedPipeServerProcessId の PID から得る (PID の隙が残る旨を契約に書く)。 */
CPLAT_EXPORT int CPLAT_API cplat_named_pipe_get_peer_account(HANDLE pipe, cplat_account_kind kind,
                                                             cplat_account_id *id_out, cplat_error *detail_out);
```

```c
/* 案 B: PID を基準にする (旧版の推奨)。各トランスポートが PID を得て渡す。 */
CPLAT_EXPORT int CPLAT_API cplat_account_get_process(uint32_t process_id, cplat_account_kind kind,
                                                     cplat_account_id *id_out, cplat_error *detail_out);
```

```text
案 C: 案 A と案 B の両方を公開する。
```

- **共通の契約** (どの案でも同じ): `kind` は `cplat_account_get_current` と同じ型で USER と GROUP を受け付けます。Linux は実効 ID (`SO_PEERCRED` と同じ)、Windows はプロセスまたは偽装のトークンです。引数の順は既存の識別子の取得 (`cplat_account_get_current`、`cplat_account_lookup_name`) と同じ「対象、条件、`id_out`、`detail_out`」です。失敗は分類した結果コードで返し、`cplat_ipc` が「確かめられなければ拒否」へ変えます。
- **Q-002 との関係**: [Q-002](#q-002-windows-のトランスポートの構成) で B を選ぶと、Windows の `cplat_ipc` が使うのは名前付きパイプの関数だけです。`cplat_socket_get_peer_account` の Windows 実装は、`net` が Unix ドメイン ソケットを扱わない間は `CPLAT_ERR_UNSUPPORTED` を返す契約になります。
- **調査役の見立て**: 案 A と同じです (確度は高)。旧版の推奨 (案 B) と食い違います。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 接続のハンドルを基準にする関数だけを公開し、PID を引数に取る公開関数は作らない。
- ➖ B: PID を基準にする `cplat_account_get_process` を公開する。
- ➖ C: 両方を公開する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (PID の再利用の競合を公開の契約に含めない)  
理由: 接続のハンドルを基準にすると、Linux と Windows のパイプのサーバー側で相手の資格を原子的に得られ、競合が残るのは Windows のパイプのクライアント側だけになります。その残る隙も、公開関数の内部に閉じて契約に明記できます。PID を基準にする関数は、リポジトリに利用者のない汎用の操作を、競合を含んだ形で公開することになります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-001](#q-001-セキュリティ契約を所有する層)、[Q-002](#q-002-windows-のトランスポートの構成)、[Q-004](#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-012](#q-012-同一ユーザー確認の便利関数の要否)、[Q-021](#q-021-ソケットの接続相手の関数の配置の見直し)

### Q-004 接続相手の関数と所有者限定の生成の配置

**Status**

解決済み

**Question**

[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準) の関数と [Q-005](#q-005-所有者限定の公開の形) の所有者限定の生成を、どの公開ヘッダーに置きますか。

**Context**

- **既存の構成**: `cplat/account/account.h` は `base/` だけに依存し、`cplat/net/socket.h` は `base/` と `clock/` だけに依存します。`net` の公開ヘッダーは OS のヘッダーを取り込まず、`PLATFORM_*` の分岐も置きません (`docs/coding-guideline.md` の「net カテゴリの公開面の方針」)。Windows 専用の公開ヘッダーには、接尾辞 `_windows` の前例 (`cplat/runtime/process_priority_windows.h`) があります。`cplat/win32/win32.h` は UTF-8 の境界のラッパー専用で、共通の結果コードへの変換を範囲外としています (`docs/functional-spec/win32.md`)。
- **各案の具体例**:

```text
案 A (推奨): 操作の対象のカテゴリに置く
  cplat/net/socket.h                       cplat_socket_get_peer_account (account.h を取り込む)
  cplat/net/named_pipe_windows.h (新設)    名前付きパイプの所有者限定の作成と cplat_named_pipe_get_peer_account
  cplat/sync/sync.h                        cplat_interprocess_lock の所有者限定の指定 (Q-007 で必要な場合)
案 B: アカウントに集める
  cplat/account/account_peer.h (新設)      接続相手の関数 (net/socket.h を取り込む)
  cplat/account/owner_security_windows.h   所有者限定の作成
案 C: すべてを cplat/account/account.h に置く (net と Windows の型への依存が account.h に入る)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 操作の対象のカテゴリ (`net`、Windows 専用の `net/named_pipe_windows.h`、`sync`) に置く。
- ➖ B: `cplat/account/` の新しいヘッダーに集める。
- ➖ C: `cplat/account/account.h` にまとめる。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 既存の「生成の指定は生成する関数に付ける」形 (`CPLAT_FILE_OPEN_OWNER_ONLY` は `crt/file.h`) との一致  
理由: 利用者はソケットやパイプを扱うヘッダーを見れば、相手の確認と保護の指定を同じ場所で見つけられます。`net` は識別子の型のために `account.h` を取り込みますが、`account.h` は OS のヘッダーを含まないため、`net` の公開面の方針に反しません。  
重要な制約: 名前付きパイプを `net` に置くと、`docs/functional-spec/net.md` の「IPv4 のソケット」の範囲を広げることになります ([Q-013](#q-013-機能仕様の記載先))。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-005](#q-005-所有者限定の公開の形)、[Q-013](#q-013-機能仕様の記載先)、[Q-019](#q-019-プロセス間ロックへの所有者限定の指定)、[Q-021](#q-021-ソケットの接続相手の関数の配置の見直し)

### Q-005 所有者限定の公開の形

**Status**

解決済み

**Question**

所有者限定の保護 (BL-003) を、どの形で公開しますか。

**Context**

- **現状**: `cplat_ipc_internal_win_make_owner_security` (`ipc_win_security.c` 71〜132 行) は `SECURITY_ATTRIBUTES` と記述子を返し、呼び出し側が `LocalFree` で解放します (`ipc_transport_pipe_windows.c` 1120 行、`ipc_transport_unix_windows.c` 1408 行)。
- **既存の前例**: `CPLAT_FILE_OPEN_OWNER_ONLY` は生成する関数の指定で、作成後に権限を読み直して確かめ、確かめられなければ作成したものを消して失敗を返します。権限の値の意味は対象の種類で変わるため (ファイルは `FA`、パイプは `GA`)、生成する関数が対象に合う値を選びます。
- **各案の具体例**:

```c
/* 案 A (推奨): 生成する関数の指定にする。OS の型も寿命の管理も利用側へ出さない。 */
#define CPLAT_NAMED_PIPE_OWNER_ONLY (1U << 0) /* 実行ユーザーだけに接続を許す (Q-006 の許可対象) */
CPLAT_EXPORT int CPLAT_API cplat_named_pipe_create(const char *name, uint32_t flags, ...,
                                                   HANDLE *pipe_out, cplat_error *detail_out);
/* FILE_FLAG_FIRST_PIPE_INSTANCE と PIPE_REJECT_REMOTE_CLIENTS は安全な既定として常に付ける
 * (現行の ipc_transport_pipe_windows.c 1100〜1117 行と同じ)。 */
```

```c
/* 案 B: Windows 専用の不透明オブジェクト (旧版の推奨) */
CPLAT_EXPORT int CPLAT_API cplat_owner_security_create(uint32_t flags, cplat_owner_security **security_out,
                                                       cplat_error *detail_out);
CPLAT_EXPORT LPSECURITY_ATTRIBUTES CPLAT_API cplat_owner_security_get_attributes(const cplat_owner_security *s);
CPLAT_EXPORT void CPLAT_API cplat_owner_security_dispose(cplat_owner_security *security);
```

```c
/* 案 C: 現行と同じ SECURITY_ATTRIBUTES と記述子を返し、利用側が LocalFree で解放する */
CPLAT_EXPORT int CPLAT_API cplat_owner_security_make(SECURITY_ATTRIBUTES *attributes_out,
                                                     PSECURITY_DESCRIPTOR *descriptor_out, cplat_error *detail_out);
```

- **調査役の見立て**: 案 A (確度は高)。案 B は Windows 専用で対称でなく、権限の値の意味が対象で変わるため汎用のオブジェクトにすると誤用できる、という見立てです。旧版の推奨 (案 B) と食い違います。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 生成する関数の「所有者限定」の指定にする (`CPLAT_FILE_OPEN_OWNER_ONLY` と同じ形)。
- ➖ B: Windows 専用の不透明オブジェクト `cplat_owner_security` で `LPSECURITY_ATTRIBUTES` を渡す。
- ➖ C: `SECURITY_ATTRIBUTES` と記述子を返し、利用側が `LocalFree` で解放する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (作成後の検証まで公開関数が責任を持ち、解放の取り違えを起こせない) と、既存の両 OS 共通の形との一致  
理由: A は `cplat_file_open` と同じ使い方になり、利用側は権限の組み立ても解放も扱いません。継承の可否 (`bInheritHandle`) も公開関数の内部で「継承しない」に固定できます。B と C は、Windows の型と記述子の寿命を利用側へ出します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-001](#q-001-セキュリティ契約を所有する層)、[Q-004](#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-006](#q-006-所有者限定の-dacl-の許可対象)、[Q-008](#q-008-セキュリティ記述子の構築方式)、[Q-018](#q-018-名前付きパイプの作成関数の引数)

### Q-006 所有者限定の DACL の許可対象

**Status**

解決済み

**Question**

`libcplat` の内部の単一の実装で作る「所有者限定」の DACL は、どの主体に許可しますか。

**Context**

- **現状の 3 つの契約**: [Q-001](#q-001-セキュリティ契約を所有する層) の表のとおり、`crt/file.c` は実行ユーザー、`SY`、`BA`、`cplat_ipc` のパイプは実行ユーザーと `SY`、ミューテックスは実行ユーザーだけです。`BA` の有無の違いに、コメントやテストで示された理由はありません。`crt/file.c` の 818〜819 行は、昇格したプロセスで所有者が Administrators になるため `OW` ではなく実行ユーザーの SID を指定する理由を記しています。
- **昇格の経路は別の契約**: `elevated_process.c` (1794〜1797 行) は、別のアカウントで昇格した子が書き込むために `BA` に書き込みだけを許します。所有者限定とは目的が異なります。
- **調査役の見立て**: 実行ユーザー、`SY`、`BA` への統一 (案 A) を推奨しています。`BA` は SeDebug の特権などで元々到達できるため保護の水準は実質変わらない、ただし IPC の保護の契約の変更なので所有者の判断が要る、という見立てです。
- **各案の具体例**:

```text
案 A (推奨): 所有者限定 = 実行ユーザー + SY + BA (crt/file.c と同じ)。昇格の経路は同じ構築の別の設定として残す。
案 B: 最小権限 = 実行ユーザーだけ。SY が必要な場合 (サービスとの通信) は呼び出し側が指定を足す。crt/file.c も変える。
案 C: 現行の 3 つの契約のまま、構築の実装だけを共通にする。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 実行ユーザー、`SY`、`BA` に統一し、昇格の経路は別の設定として残す。
- ➖ B: 実行ユーザーだけに統一し、`SY` は指定で足せるようにする。
- ➖ C: 現行の 3 つの契約を維持し、実装だけを共通にする。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 契約の統一 (同じ「所有者限定」という言葉が対象で違う意味を持たないこと)  
理由: すでに公開されている `CPLAT_FILE_OPEN_OWNER_ONLY` の契約に合わせれば、公開済みの意味を変えずに 1 つの定義へまとめられます。管理者と SYSTEM は OS の特権で保護を越えられるため、許可に含めても実行ユーザー以外の一般ユーザーを拒む効果は変わりません。  
重要な制約: 最小権限を優先する場合は B です。B は公開済みの `CPLAT_FILE_OPEN_OWNER_ONLY` の契約を狭める破壊的な変更になります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-001](#q-001-セキュリティ契約を所有する層)、[Q-005](#q-005-所有者限定の公開の形)、[Q-008](#q-008-セキュリティ記述子の構築方式)

### Q-007 Windows の二重起動の排他の方式

**Status**

解決済み

**Question**

[Q-002](#q-002-windows-のトランスポートの構成) で A または C を選び、Windows の Unix ドメイン ソケットが残る場合に、同じ宛先のサーバーの二重起動をどの方式で排他しますか (B を選んだ場合は回答不要です)。

**Context**

- **現状**: `acquire_instance_mutex` (`ipc_transport_unix_windows.c` 1364〜1425 行) は `Global\cplat-ipc-<SID とアドレスのハッシュ>` のミューテックスで排他します。他のユーザーが同じ名前を先に作ると起動を妨害でき、ソケット ファイルとは別の名前空間のため整合を自前で保っています。
- **既存の機能**: `cplat_interprocess_lock_open` (`prod/include/cplat/sync/sync.h` 378 行) はファイルのロックで、プロセスの終了時に OS が解放します。ただしロック ファイルは所有者限定で作られません (Linux は 0666、Windows は既定の ACL。調査役の確認)。
- **各案の具体例**:

```text
案 A (推奨): ソケットと同じ親ディレクトリに <名前>.lock を置き、cplat_interprocess_lock を所有者限定の指定で開いて排他する。
            親ディレクトリも所有者限定で作る。Global\ の名前とハッシュは不要になる。
案 B: 現行のミューテックスを、Q-005 の所有者限定の公開の形で作り直す。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 親ディレクトリのロック ファイルを、所有者限定の指定を足した `cplat_interprocess_lock` で排他する。
- ➖ B: 現行の名前付きミューテックスを、所有者限定の公開の形で作り直す。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (他のユーザーによる起動の妨害の除去) と、既存の機能の再利用  
理由: 保護の単位がソケット ファイルと同じディレクトリのアクセス権になり、別の名前空間を管理する必要がなくなります。`cplat_interprocess_lock` に所有者限定の指定を足すことは、ほかの利用者のロック ファイルの弱点 (0666) も解消します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-002](#q-002-windows-のトランスポートの構成)、[Q-005](#q-005-所有者限定の公開の形)、[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-019](#q-019-プロセス間ロックへの所有者限定の指定)

### Q-008 セキュリティ記述子の構築方式

**Status**

解決済み

**Question**

`libcplat` の内部の単一の実装で、セキュリティ記述子を SDDL の文字列とバイナリの ACL のどちらで組み立てますか。

**Context**

- **現状**: `crt/file.c` と `ipc_win_security.c` は SID を文字列にして SDDL (`D:P(A;;GA;;;%s)` など) を作り、`ConvertStringSecurityDescriptorToSecurityDescriptorW` で変換します。`elevated_process.c` は `InitializeAcl`、`AddAccessAllowedAce`、`SetSecurityDescriptorDacl` を使い、SID の文字列化を経ません。
- **BL-020 との関係**: SDDL を使うと、権限の値が 2^32 以上の SID の文字列化が Windows の SDDL の解釈と一致するか (BL-020) が、保護の正しさの前提になります。バイナリの ACL ではこの経路がなくなり、BL-020 は公開関数 `cplat_account_id_to_string` の書式だけの問題になります ([Q-010](#q-010-bl-020-を扱う案件と確認の形))。
- **バイナリの ACL の注意点**: 継承を止める `D:P` に相当する `SE_DACL_PROTECTED` を `SetSecurityDescriptorControl` で設定します。作成後の読み直しの検証 (`crt/file.c` の `owner_only_verify`) は方式によらず残します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) バイナリの ACL で組み立て、SID の文字列化を経ない。
- ➖ B: SDDL の文字列で組み立てる。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (文字列の書式化と解析を保護の経路から外す)  
理由: SID の値をそのまま ACL へ入れるため、書式の差や切り詰めで別の DACL になる失敗の種類がなくなります。`elevated_process.c` に実績のある手順があり、統一の後は 1 か所の実装になります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-006](#q-006-所有者限定の-dacl-の許可対象)、[Q-010](#q-010-bl-020-を扱う案件と確認の形)

### Q-009 libcplat の内部の重複の移行範囲

**Status**

解決済み

**Question**

[Q-001](#q-001-セキュリティ契約を所有する層) の内部の単一の実装へ、`libcplat` の既存の重複をどこまでこの案件で移しますか。

**Context**

- **対象**: [Q-001](#q-001-セキュリティ契約を所有する層) の表の 7 か所です。`account_windows.c` と `account_token_windows.c` はトークンから識別子を得る本体で、ほかの 4 か所 (`crt/file.c`、`runtime/elevated_process.c`、`runtime/process.c`、`trace/backends/eventlog/trace_eventlog.c`) は現在のユーザーの `TokenUser` を独自に読みます。`trace_eventlog.c` は固定長の領域と 1 回だけの初期化 (`cplat_call_once`) を使い、確保の失敗の経路がありません。
- **各案の影響**:
    - 案 A: 7 か所をすべて移し、`cplat_ipc` の分と合わせて重複を 0 にします。`libcplatTest` の該当するテスト (`crt/fileTest`、`runtime/elevatedProcessTest`、`runtime/processTest`、`trace` のテスト) の注入の位置が変わります。
    - 案 B: `cplat_ipc` が使う経路 (接続相手、所有者限定の作成) と `crt/file.c` だけを移し、ほかは残課題にします。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 7 か所をすべてこの案件で移す。
- ➖ B: `cplat_ipc` の経路と `crt/file.c` だけを移し、ほかは残課題にする。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: cplat の理想の最終形を保ち、新しい機構の導入時に既存の箇所の移行を先送りしないこと  
理由: 単一の実装を設けても既存の重複を残すと、契約の定義が再び分かれます。同じ変更で移せば、テストの注入の位置の変更も 1 回で済みます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-001 です。

**Related**

[Q-001](#q-001-セキュリティ契約を所有する層)、[Q-006](#q-006-所有者限定の-dacl-の許可対象)

### Q-010 BL-020 を扱う案件と確認の形

**Status**

解決済み

**Question**

対策元の BL-020 (権限の値が 2^32 以上の SID の文字列化の Windows での確認) を、どの案件でどの形で確かめますか。

**Context**

- **経緯と背景**: 推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` 180 行) は BL-020 を BL-013、BL-017 と同じ P08 (案件 `261220-cplat-ipc-test-completion`) に割り当てました。この判断は両案件で重なるため、この Q に置き、`261220-cplat-ipc-test-completion-discussion.md` からはこの Q を参照します。
- **確かめ直した事実**: 書式化は `prod/libsrc/cplat/account/account_id.c` の `account_id_format` (342〜422 行。2^32 以上の分岐は 363〜383 行) で、公開関数 `cplat_account_id_to_string` の実装です。小文字の 16 進数字の表 (345 行) で 12 桁を出力します。`test/src/libcplatTest/account/accountIdTest/accountIdTest.cc` の 1030 行と 1055 行に cplat の中での往復のテストがありますが、Windows の `ConvertSidToStringSidW` の出力との比較はありません。公式に定義された識別子の権限はすべて 2^32 未満です (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c6ce4275-3d90-4890-ab3a-514745e4637e)。
- **最終像での位置付け**: [Q-008](#q-008-セキュリティ記述子の構築方式) で A を選ぶと SDDL の経路がなくなり、[Q-001](#q-001-セキュリティ契約を所有する層) で A を選ぶとミューテックスの名前のハッシュ ([Q-002](#q-002-windows-のトランスポートの構成) で B なら削除) もなくなります。BL-020 は「公開関数の出力が OS の正規の書式と一致する」という `account` の製品の契約の確認だけになり、IPC のテストとは関係がなくなります。
- **各案の具体例**:

```cpp
// 案 A: この案件で、accountIdTest の Windows の節に、OS の関数を基準値とする恒久テストを置く
TEST(accountIdTest, to_string_matches_convert_sid_to_string_sid_authority_2_pow_32)
{
    // Arrange
    SID_IDENTIFIER_AUTHORITY authority = {{0x00, 0x01, 0x00, 0x00, 0x00, 0x00}}; // [状態] - 権限 2^32 を用意する。
    // (AllocateAndInitializeSid で SID を作り、ConvertSidToStringSidW と cplat_account_id_to_string の結果を比べる)
}
```

```text
案 B: 案件 261220-cplat-ipc-test-completion で、同じ恒久テストを置く。
案 C: 一時的な確認用のプログラムで確かめ、結果を記録してから削除する。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) この案件で、`accountIdTest` の Windows の節に `ConvertSidToStringSidW` を基準値とする恒久テストを追加する。
- ➖ B: 案件 `261220-cplat-ipc-test-completion` で、同じ恒久テストを追加する。
- ➖ C: 一時的な確認用のプログラムで確かめ、記録してから削除する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 確認の対象と実装の所在の一致と、製品の振る舞いの回帰の検出  
理由: 確認の対象は `account` の公開関数で、この案件は同じ `account` を変更し、Windows の確認も行います。mock 自体の確認ではなく製品の契約の確認なので、書式化を将来変えたときにも不一致を検出できる恒久テストが適します。  
重要な制約: テストのソースから Windows API を直接呼ぶため、`advapi32` のリンクの指定が `accountIdTest/makepart.mk` に要るかを実装時に確かめます。推進計画の P08 から BL-020 を外した記録を、両案件の第 3 ゲートの前にそろえます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-008](#q-008-セキュリティ記述子の構築方式)、[Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い)、`261220-cplat-ipc-test-completion-discussion.md` の Q-002、[Q-020](#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)

### Q-011 SID の書式が Windows と異なる場合の扱い

**Status**

解決済み

**Question**

[Q-010](#q-010-bl-020-を扱う案件と確認の形) の確認で、権限の値が 2^32 以上の SID の `cplat_account_id_to_string` の出力が `ConvertSidToStringSidW` の出力と異なった場合 (例: 16 進の大文字と小文字)、どう扱いますか。

**Context**

- **公式の文法**: MS-DTYP 2.4.2.1 は権限が 2^32 以上の場合を `"0x" 12HEXDIG` と定め、大文字と小文字を指定していません (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c92a27b1-c772-4fa7-a432-15df5f1b66a1)。読み取り側の `account_id_read_authority` (`account_id.c` 577〜630 行) は大文字と小文字の両方を受け付けます。
- **公式ではない実装 (参考)**: ReactOS は小文字の 12 桁で出力します。Wine には、Microsoft の実装が 2^32 - 1 を超える値を扱えないという趣旨のコメントがあります (旧版の調査役の確認)。Windows が 2^32 以上の権限を拒否すると分かった場合は、この Q とは別の Q で扱いを確認します。
- **差があった場合の影響**: 利用側が SID の文字列を OS やほかのツールの出力と比べると一致しません。修正すると往復のテスト (`accountIdTest.cc` 1030 行、1055 行) の期待値も変わります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `account_id_format` を `ConvertSidToStringSidW` の出力に合わせ、恒久テストで一致を保つ。
- ➖ B: 現行の書式を cplat の仕様として維持し、OS との差を正本に記載する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: cplat の API 設計の優先順位 (世間の事例に近い両 OS 共通の基盤)  
理由: SID の文字列は OS やほかのツールの出力と比べられるため、OS と同じ出力にしておけば一致しない事態を防げます。影響するのは権限の値が 2^32 以上の SID だけです。  
重要な制約: 差がなければこの Q の決定は適用されません。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-010](#q-010-bl-020-を扱う案件と確認の形)、[Q-020](#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)

### Q-012 同一ユーザー確認の便利関数の要否

**Status**

解決済み

**Question**

「接続相手が現在のユーザーと同じか」を 1 回で確かめる便利関数を、`libcplat` の公開 API に加えますか。

**Context**

- **経緯と背景**: [Q-001](#q-001-セキュリティ契約を所有する層) の A では、`cplat_ipc` の相手の確認は「現在のユーザーの取得、相手の取得、`cplat_account_id_equals` の比較」の 3 呼び出しで、トランスポートに依存しない共有のコード (`ipc_server.c`、`ipc_client.c` の側) に 1 か所だけ置けます。`docs/coding-guideline.md` の「ラッパーを作る条件」は、既存の API を組み合わせるだけの関数を増やさない方針です。対策元の BL-016 (共通サービス空間) のグループや許可リストの照合では、同一ユーザーの比較だけでは足りません。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 加えない。`cplat_ipc` の共有のコードで取得と比較を組み合わせる。
- ➖ B: 同一ユーザー確認の便利関数を加える。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 公開 API の最小化と規範との整合  
理由: 取得と比較の基本の操作だけを公開すれば、BL-016 のアクセス権のポリシーも同じ部品で組めます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-001](#q-001-セキュリティ契約を所有する層)、[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準)

### Q-013 機能仕様の記載先

**Status**

解決済み

**Question**

追加する機能 (接続相手のアカウントの取得、所有者限定の作成) と、[Q-002](#q-002-windows-のトランスポートの構成) の結果のトランスポートの構成を、`docs/functional-spec/` のどの文書へ反映しますか。

**Context**

- **規則**: `app/cplat/AGENTS.md` の「機能の増減と機能仕様の同期」は、機能の追加と同じ変更で要件 ID と UUID 付きの行と節を加えることを求めます。機能仕様には関数名やヘッダーを書きません。
- **既存の文書**: `account.md` はアカウントの識別子と起動用の資格、`net.md` は IPv4 のソケット、`crt.md` はファイル (所有者限定の作成を含む)、`sync.md` はプロセス間のロック、`ipc.md` はトランスポートの構成 (要件 `CPLAT-IPC-COMP-002`) を扱います。`win32.md` は UTF-8 の境界のラッパー専用です。
- **各案の具体例**:

```text
案 A (推奨): 機能の対象の文書に置く
  net.md     接続相手のアカウントの取得、名前付きパイプ (Windows) の所有者限定の作成。概要の「IPv4」の範囲を改める
  sync.md    プロセス間のロックの所有者限定 (Q-007 で A の場合)
  account.md 「所有者限定」の許可対象の定義 (Q-006) を 1 か所に置き、crt.md、net.md、sync.md から参照する
  ipc.md     CPLAT-IPC-COMP-002 と接続相手の確認の表 (84〜86 行) を Q-002 の結果に合わせる
案 B: 新しい security.md に、接続相手と所有者限定をまとめる (README.md と要件 ID の接頭辞も更新する)
案 C: account.md にすべて置く
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 機能の対象の文書に置き、許可対象の定義は `account.md` の 1 か所にまとめる。
- ➖ B: 新しい `security.md` にまとめる。
- ➖ C: `account.md` にすべて置く。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: [Q-004](#q-004-接続相手の関数と所有者限定の生成の配置) の公開ヘッダーの配置との対応と、定義の重複の回避  
理由: 利用側は機能の対象 (ファイル、ソケット、ロック) から仕様を探すため、対象の文書に置くと見つけやすくなります。許可対象の定義を 1 か所にすれば、[Q-006](#q-006-所有者限定の-dacl-の許可対象) の統一が文書でも保たれます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-002](#q-002-windows-のトランスポートの構成)、[Q-004](#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-006](#q-006-所有者限定の-dacl-の許可対象)

### Q-014 受入確認の OS 範囲

**Status**

解決済み

**Question**

この案件の受入確認を、どの OS とどの権限の範囲で行いますか。

**Context**

- **経緯と背景**: この案件は両 OS の `libcplat` と `libcplat_ipc` を変えます。Windows 専用のソースの条件網羅の判定方法は、`261220-cplat-ipc-test-completion-discussion.md` の Q-001 で決め、この案件もその判定に従います。
- **権限の制約**: 別のユーザーによる接続の拒否の実機確認には、別のアカウントの環境が要ります (推進計画の P11 と P15 の前提)。一般ユーザーの環境では、同じユーザーの成功の経路、引数の誤り、所有者限定の作成と読み直しの検証、BL-020 の比較 ([Q-010](#q-010-bl-020-を扱う案件と確認の形)) を確かめられます。
- **影響の範囲**: [Q-009](#q-009-libcplat-の内部の重複の移行範囲) で A を選ぶと `libcplat` の複数のカテゴリ (`crt`、`runtime`、`trace`) に変更が及び、[Q-002](#q-002-windows-のトランスポートの構成) で B を選ぶと `app/process-orchestration-sample` のテストも変わります。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 変更したディレクトリの局所の `make` と `make test` を両 OS で行い、Windows 専用ソースは `261220-cplat-ipc-test-completion-discussion.md` の Q-001 の判定に従う。別のユーザーの拒否の実機確認は P11 (BL-016) に委ね、両 OS の CI の結果を確かめる。
- ➖ B: A に加え、別のアカウントの環境を用意して、この案件で別のユーザーの拒否まで確かめる。
- ➖ C: Linux の確認だけを受入の条件とし、Windows の確認を別の案件へ送る。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 変更の影響に見合う確認と、環境の制約との整合  
理由: 変更の大半は Windows の経路のため、Windows での確認は欠かせません。複数のカテゴリと別の app に及ぶため、局所の確認に加えて CI で両 OS の結果を確かめます。別のアカウントの環境は P11 の前提として用意される予定です。  
重要な制約: `app/cplat` 全体のテストは Windows で約 3 時間かかるため、行う場合は改めてユーザーに確認します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-009](#q-009-libcplat-の内部の重複の移行範囲)、[Q-010](#q-010-bl-020-を扱う案件と確認の形)、`261220-cplat-ipc-test-completion-discussion.md` の Q-001、Q-009

### Q-015 先行案件との実施順序

**Status**

解決済み

**Question**

実施中の先行案件 `261220-cplat-test-placement-exceptions` と、この案件の進め方をどう調整しますか。

**Context**

- **経緯と背景**: 先行案件は 2026-12-20 11:47 に第 2 ゲートが承認され、`test/include/mock_cplat.h`、`test/libsrc/mock_cplat/`、`test/src/libcplatTest/` を変更しています。その最終仕様は「1 本の本番ソースは 1 つのテスト ディレクトリだけが `TEST_SRCS` に指定し、テスト対象外の内部関数は `ADD_SRCS` で取り込まず mock で置き換える」と定めます。この案件で `ipc_win_security.c` を削除すると、`ipcTransportPipeTest` と `ipcTransportUnixWindowsTest` の `ADD_SRCS` からもこのソースが消え、同じ方針に近づきます。
- **案件 `261220-cplat-ipc-test-completion` との順序**: BL-017 の着手の時期は、その案件の Q-002 で決めます。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 検討と最終仕様は先行案件と並行して進め、実装は先行案件の完了後に始める。
- ➖ B: 先行案件の完了を待ってから検討を再開する。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:21:00 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: ファイルの競合の回避と待ち時間の短縮  
理由: 検討の文書は先行案件の変更対象と重なりません。設計の合意を先に終えておけば、先行案件の完了の直後に実装へ入れます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

`261220-cplat-ipc-test-completion-discussion.md` の Q-002

### Q-016 重なるファイルを変える 3 案件の実装の順序

**Status**

解決済み

**Question**

実装で同じファイルを変える 3 案件 (この案件、`261220-cplat-account-pam-verification`、`261220-cplat-ipc-test-completion`) を、どの順で実装しますか。

**Context**

- **経緯**: 3 案件とも回答がそろい、最終仕様へ進めます。3 案件とも実装は先行案件 `261220-cplat-test-placement-exceptions` の完了の後です ([Q-015](#q-015-先行案件との実施順序)、ほかの 2 案件も同じ)。Doxygen の残件の Q-011 と Q-023 で、ユーザーは「ファイルが重ならなければ並行してよい」と回答しています。重なる場合の順序は、まだ決まっていません。
- **この案件と PAM の案件の重なり**: どちらも `prod/libsrc/cplat/account/account_token_windows.c` と `account_windows.c` を変えます。この案件は TokenUser の読み取り 7 か所 (この 2 ファイルと `runtime/process.c`、`runtime/elevated_process.c`、`crt/file.c`、`trace/backends/eventlog/trace_eventlog.c`、`cplat_ipc` の `ipc_win_security.c`) を内部の 1 つの実装へ寄せます。PAM の案件は、Windows だけの資格の機能を `account_token_windows.h` などの Windows 専用ヘッダーへ移し、`process.h` の起動ユーザーの指定から `kind` を外します (`runtime/process.c` も変わります)。
- **この案件と IPC の案件の重なり**: この案件は、Windows の Unix ドメイン ソケットの経路と `cplat_ipc_backend` を削除します ([Q-002](#q-002-windows-のトランスポートの構成))。IPC の案件は、`mock_cplat_ipc` を API 表の方式へ移し、`exportTest` で同じ表を照合します。`cplat_ipc` の公開 API (backend の指定を含む) が両方の変更対象になります。
- **各順序の影響**:
    - IPC の案件を先にすると、API 表ができた後にこの案件が backend を削除します。表から項目を消す変更になり、`exportTest` が消し忘れを検出します。
    - この案件を先にすると、IPC の案件は最終の API で一度だけ表を作れます。ただし、IPC の案件 (規模が小さい) が、この案件 (規模が大きい) の完了まで待ちます。
    - PAM の案件を先にすると、この案件の TokenUser の集約は、Windows 専用ヘッダーへ移した後の関数に対して行えます。PAM の案件の変更は、宣言の移動と `kind` の削除が中心で、規模が小さめです。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) IPC の案件、PAM の案件、この案件の順に実装する。重ならない部分の並行は、着手の直前に重なりを確かめたうえで行う。
- ➖ B: PAM の案件、この案件、IPC の案件の順に実装する (IPC の案件の表を最終の API で一度だけ作る)。
- ➖ C: この案件、PAM の案件、IPC の案件の順に実装する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 14:27:36 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 変更が小さく独立した案件から順に終え、大きな案件の作業中の衝突を減らすこと  
理由: IPC の案件と PAM の案件は規模が小さく、先に終えるとこの案件の待ちが短くなります。API 表が先にあれば、この案件の backend の削除の漏れを `exportTest` が検出します。PAM の案件を先に終えると、この案件の集約の対象が、Windows 専用ヘッダーへ移した後の最終の形になります。  
重要な制約: いずれの順でも、同じファイルを 2 つの案件で同時に変えません。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-007 です。

**Related**

[Q-002](#q-002-windows-のトランスポートの構成)、[Q-015](#q-015-先行案件との実施順序)、`261220-cplat-account-pam-verification-discussion.md` の Q-001、`261220-cplat-ipc-test-completion-discussion.md` の Q-004、`261220-cplat-account-pam-verification-discussion.md` の [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序)

### Q-017 名前付きパイプへ固定した後の二重起動の排他

**Status**

解決済み

**Question**

Windows の `cplat_ipc` を名前付きパイプだけにした後、同じ宛先のサーバーの二重起動を、どの方式で排他しますか。

**Context**

- **経緯と背景**: 最終仕様の点検で、決定の間に矛盾が見つかりました。[Q-007](#q-007-windows-の二重起動の排他の方式) は「[Q-002](#q-002-windows-のトランスポートの構成) で A または C を選び、Windows の Unix ドメイン ソケットが残る場合」の質問で、B を選んだ場合は回答不要としていました。Q-002 の回答は B (Windows は名前付きパイプだけ) でしたが、Q-007 にも A の回答があり、簡易 ADR の LADR-004 は Q-007 の A (親ディレクトリのロック ファイル) を決定として記録しています。名前付きパイプには親ディレクトリがないため、この方式はそのままでは適用できません (最終仕様の 186〜187 行目)。このため、名前付きパイプの場合の方式を改めて確かめます。
- **用語**:
    - **`FILE_FLAG_FIRST_PIPE_INSTANCE`**: `CreateNamedPipeW` の指定です。同じ名前のパイプがすでにあれば、作成が `ERROR_ACCESS_DENIED` で失敗します (see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createnamedpipea)。
    - **抽象名前空間**: Linux の Unix ドメイン ソケットの、ファイルを作らない名前の空間です。同じ名前の `bind()` は `EADDRINUSE` で失敗します。
- **確かめた事実**:
    - 名前付きパイプの経路は、最初のインスタンスにだけ `FILE_FLAG_FIRST_PIPE_INSTANCE` を付けます ([ipc_transport_pipe_windows.c](../../../prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c) の 1098〜1106 行目)。最初のインスタンスの作成が `ERROR_ACCESS_DENIED` で失敗すると、`CPLAT_ERR_BUSY` を返します (同じファイルの 624〜628 行目)。名前付きパイプの経路には、ミューテックスもロック ファイルもありません。
    - Linux は、抽象名前空間の `bind()` の失敗を二重起動の排他とし ([ipc_transport_unix_linux.c](../../../prod/libsrc/cplat_ipc/ipc_transport_unix_linux.c) の 615 行目のコメント)、`EADDRINUSE` を `CPLAT_ERR_BUSY` にします (同じファイルの 1123〜1126 行目)。
    - パイプ名は `\\.\pipe\<名前空間>-u-<一時ディレクトリのパスのハッシュ>-<インスタンス>-<宛先>` などの形で、ほかのユーザーも推測できます ([ipc_endpoint.c](../../../prod/libsrc/cplat_ipc/ipc_endpoint.c) の 169 行目と 188 行目)。ほかのユーザーが先に同じ名前のパイプを作ると、サーバーは `CPLAT_ERR_BUSY` で起動できません。ただし、両側が相手のユーザーを確かめ、異なれば接続を拒否するため (最終仕様の「IPC の両端で同一ユーザーかを判定」の節、102〜112 行目)、なりすましにはなりません。Linux の抽象名前空間も、名前に権限がないため同じ性質です。
- **各案の具体例**:

```text
案 A (推奨): FILE_FLAG_FIRST_PIPE_INSTANCE だけで排他する (現行の名前付きパイプの経路のまま)。
            最初のインスタンスの作成が ERROR_ACCESS_DENIED なら CPLAT_ERR_BUSY。
            LADR-004 の「親ディレクトリのロック ファイル」の決定は、この回答で置き換える。
```

```text
案 B: 案 A に加えて、ユーザーごとのディレクトリ (例: %LOCALAPPDATA% の下) に <宛先>.lock を置き、
      cplat_interprocess_lock で排他してからパイプを作る。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `FILE_FLAG_FIRST_PIPE_INSTANCE` だけで排他します。
- ➖ B: 加えて、ユーザーごとのディレクトリのロック ファイルで排他します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:53:32 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 両 OS の対称 (OS の名前の空間で排他する) と、最終像の簡素さを優先しました。  
理由: A は、Linux の抽象名前空間の `bind()` と同じく、通信の名前そのものの作成で排他します。ロック ファイルと別の名前空間の整合を保つ処理が要りません。B のロック ファイルは、ほかのユーザーが先にパイプ名を作る妨害を防げず (パイプの作成は B でも失敗します)、ファイルの残骸の扱いが新たに生じます。  
重要な制約: A でも B でも、ほかのユーザーによる起動の妨害 (サービスの拒否) は残ります。接続の拒否 (なりすましの防止) は、両側の相手の確認が担います。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-002](#q-002-windows-のトランスポートの構成) の B (Windows は名前付きパイプだけ) と整合します。[Q-007](#q-007-windows-の二重起動の排他の方式) は Q-002 で A または C を選んだ場合の質問で、B を選んだため前提が成り立たず、Q-007 の A (親ディレクトリのロック ファイル) は決定として適用しません。簡易 ADR の LADR-004 の「Windows の二重起動の排他の方式」を、この回答で置き換えます。反映先は LADR-004 です。

**Related**

[Q-002](#q-002-windows-のトランスポートの構成)、[Q-007](#q-007-windows-の二重起動の排他の方式)、[Q-018](#q-018-名前付きパイプの作成関数の引数)、[Q-019](#q-019-プロセス間ロックへの所有者限定の指定)

### Q-018 名前付きパイプの作成関数の引数

**Status**

解決済み

**Question**

新設する `net/named_pipe_windows.h` の `cplat_named_pipe_create()` を、どの引数の形にしますか (2 つ目以降のインスタンスでの `FILE_FLAG_FIRST_PIPE_INSTANCE` の扱いを含みます)。

**Context**

- **経緯と背景**: [Q-005](#q-005-所有者限定の公開の形) の回答で、所有者限定の保護を、生成する関数の指定 (`CPLAT_NAMED_PIPE_OWNER_ONLY`) にすると決まりました。Q-005 の例は引数を `...` と省略しており、最終仕様は引数の全体を未確定としています (最終仕様の 56 行目と 128 行目)。
- **用語**: 名前付きパイプのサーバーは、同じ名前のパイプのインスタンスを接続ごとに作ります。最初のインスタンスにだけ `FILE_FLAG_FIRST_PIPE_INSTANCE` を付け、2 つ目以降には付けません (付けると自分のパイプの存在で失敗します)。
- **現行の内部の作成** ([ipc_transport_pipe_windows.c](../../../prod/libsrc/cplat_ipc/ipc_transport_pipe_windows.c) の 1091〜1125 行目): 次の値で `CreateNamedPipeU` を呼びます。最初のインスタンス (624 行目) と 2 つ目以降 (1141 行目) を、引数 `first_instance` で区別します。パイプ名は呼び出し元が `\\.\pipe\` で始まる完全な名前に組み立てます ([ipc_endpoint.c](../../../prod/libsrc/cplat_ipc/ipc_endpoint.c) の 169 行目と 188 行目)。

```c
open_mode = PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED;          /* 最初だけ | FILE_FLAG_FIRST_PIPE_INSTANCE */
pipe_mode = PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS;
max_instances = PIPE_UNLIMITED_INSTANCES;
out_buffer = in_buffer = 65536U;                                /* CPLAT_IPC_INTERNAL_PIPE_BUF_SIZE (32 行目) */
default_timeout = 0U;
attributes.bInheritHandle = FALSE;                              /* ipc_win_security.c の 128 行目 */
```

- **各案の具体例**:

```c
/* 案 A (推奨): 名前と 2 つのフラグだけを受け取り、ほかは安全な値に固定する */
#define CPLAT_NAMED_PIPE_OWNER_ONLY      0x00000001U /* 実行ユーザー、SY、BA だけに接続を許す (Q-006) */
#define CPLAT_NAMED_PIPE_FIRST_INSTANCE  0x00000002U /* 最初のインスタンス。同じ名前があれば CPLAT_ERR_BUSY */
CPLAT_EXPORT int CPLAT_API cplat_named_pipe_create(const char *name, uint32_t flags, HANDLE *pipe_out,
                                                   cplat_error *detail_out);
/* 内部で固定: PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED、
 *             PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS、
 *             PIPE_UNLIMITED_INSTANCES、送受信のバッファー 65536 [byte]、既定の待機時間 0、継承しない */
```

```c
/* 案 B: CreateNamedPipeW の各値を受け取る薄いラッパー。PIPE_REJECT_REMOTE_CLIENTS だけを強制する */
CPLAT_EXPORT int CPLAT_API cplat_named_pipe_create(const char *name, uint32_t flags, DWORD open_mode,
                                                   DWORD pipe_mode, DWORD max_instances, DWORD out_buffer_size,
                                                   DWORD in_buffer_size, DWORD default_timeout_ms,
                                                   HANDLE *pipe_out, cplat_error *detail_out);
```

```c
/* 案 C: オプションの構造体で受け取る */
typedef struct cplat_named_pipe_options
{
    const char *name;
    uint32_t flags;          /* OWNER_ONLY、FIRST_INSTANCE */
    uint32_t buffer_size;    /* 0 は既定 (65536) */
    uint32_t max_instances;  /* 0 は無制限 */
} cplat_named_pipe_options;
CPLAT_EXPORT int CPLAT_API cplat_named_pipe_create(const cplat_named_pipe_options *options, HANDLE *pipe_out,
                                                   cplat_error *detail_out);
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 名前、フラグ (`CPLAT_NAMED_PIPE_OWNER_ONLY` と `CPLAT_NAMED_PIPE_FIRST_INSTANCE`)、`pipe_out`、`detail_out` を受け取り、ほかの値は内部で固定します。
- ➖ B: `CreateNamedPipeW` の各値を受け取る薄いラッパーにし、`PIPE_REJECT_REMOTE_CLIENTS` だけを強制します。
- ➖ C: オプションの構造体で受け取ります。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:53:32 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (危険な組み合わせを指定できない) と、`cplat_file_open` の「生成の指定はフラグで渡す」形との一致を優先しました。  
理由: 現行の利用者は `cplat_ipc` だけで、固定の値はすべて現行と同じです。最初のインスタンスかどうかだけが呼び出しごとに変わるため、フラグで表せます。B は、継承や同期の入出力などの OS の値を利用側へ出し、誤った組み合わせを公開関数が検査する負担が生じます。C は、現時点で利用者のない項目を公開することになります。  
重要な制約: A で将来バッファーの大きさなどを変える場合は、関数を加えるか破壊的な変更になります。未定義のビットは `CPLAT_ERR_INVALID_ARGUMENT` とします。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-005](#q-005-所有者限定の公開の形) (生成する関数の指定) と [Q-006](#q-006-所有者限定の-dacl-の許可対象) (実行ユーザー、`SY`、`BA`) に整合し、[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他) の A は `CPLAT_NAMED_PIPE_FIRST_INSTANCE` で実現します。推奨の重要な制約に記した「未定義のビットは `CPLAT_ERR_INVALID_ARGUMENT`」も、この関数の契約に含めます。反映先は LADR-004 です。

**Related**

[Q-005](#q-005-所有者限定の公開の形)、[Q-006](#q-006-所有者限定の-dacl-の許可対象)、[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-024](#q-024-ロックの-flags-の未定義のビットの扱い)

### Q-019 プロセス間ロックへの所有者限定の指定

**Status**

解決済み

**Question**

`cplat_interprocess_lock` と `cplat_interprocess_rwlock` に、所有者限定の指定をこの案件で加えますか。

**Context**

- **経緯と背景**: [Q-004](#q-004-接続相手の関数と所有者限定の生成の配置) の A は「`cplat/sync/sync.h` の `cplat_interprocess_lock` の所有者限定の指定 (Q-007 で必要な場合)」としていました。[Q-007](#q-007-windows-の二重起動の排他の方式) の方式は名前付きパイプに適用できず、[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他) で改めて確かめます。最終仕様は、加えるかどうかと関数の形を未確定としています (最終仕様の 57 行目)。この Q の答えは Q-017 の答えに依存します (Q-017 で B を選ぶとロックが必要になります)。
- **確かめた事実**:
    - 公開関数は `cplat_interprocess_lock_open(const char *identity, cplat_interprocess_lock **lock)` と `cplat_interprocess_rwlock_open(const char *identity, cplat_interprocess_rwlock **lock)` です ([sync.h](../../../prod/include/cplat/sync/sync.h) の 378 行目と 463 行目)。
    - Linux はロック ファイルを権限 0666 (umask の適用前) で作ります ([sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) の 32 行目と 1204 行目)。Windows はセキュリティ属性に `NULL` を渡し、親ディレクトリから継承する既定の ACL で作ります ([sync_windows.c](../../../prod/libsrc/cplat/sync/sync_windows.c) の 930 行目と 975 行目)。
    - 製品の利用者は 2 か所です。`app/cplat/prod/libsrc/cplat/trace/backends/file/trace_file.c` の 1224 行目 (ログのローテーションのロック) と、`app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.c` の 161 行目です。`cplat_interprocess_rwlock_open` の製品の利用者はありません。
    - 前例の `cplat_file_open(cplat_file *file, const char *path, int flags, cplat_error *detail_out)` は、`int flags` に `CPLAT_FILE_OPEN_OWNER_ONLY` を受け取ります ([file.h](../../../prod/include/cplat/crt/file.h) の 57 行目と 155 行目)。
- **各案の具体例**:

```c
/* 案 A: 2 つの open に flags を加える (破壊的な変更)。既存の 2 か所は 0 を渡す */
#define CPLAT_INTERPROCESS_LOCK_OWNER_ONLY 0x00000001U
CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_open(const char *identity, unsigned int flags,
                                                        cplat_interprocess_lock **lock);
CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_open(const char *identity, unsigned int flags,
                                                          cplat_interprocess_rwlock **lock);
```

```c
/* 案 B: 所有者限定の別の関数を加える (既存の関数は変えない) */
CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_open_owner_only(const char *identity,
                                                                   cplat_interprocess_lock **lock);
CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_open_owner_only(const char *identity,
                                                                     cplat_interprocess_rwlock **lock);
```

```text
案 C (推奨): この案件では加えない。ロック ファイルの権限の弱点 (Linux の 0666、Windows の既定の ACL) を、
            この案件の残課題一覧 (backlog.md) に記録する。
```

**Answer**

選択方式: 単一選択

- ✅ A: 2 つの open に `unsigned int flags` を加え、`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を定義します (破壊的な変更。既存の 2 か所は 0 を渡します)。
- ➖ B: 所有者限定の別の関数 (`_open_owner_only`) を加えます。
- ➖ C: (推奨) この案件では加えず、ロック ファイルの権限の弱点を残課題一覧に記録します。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:53:32 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: C (Q-017 で A を選ぶ場合)  
優先した基準: 案件の範囲 (BL-002 と BL-003) に必要な変更に限ることを優先しました。  
理由: Q-017 で A を選ぶと、この案件の IPC はロックを使いません。ロック ファイルの権限は、ローテーションのロックとサンプルの利用者に共通する既存の弱点で、ロック ファイルを置くディレクトリの権限との関係も含めた判断が要ります。この案件の変更と切り離して記録すれば、別の案件で利用者ごとの影響を確かめて決められます。  
重要な制約: Q-017 で B を選ぶ場合は、ロックに所有者限定の指定が必要になるため、C は成り立ちません (A か B から選んでください)。理想の最終形を優先して既存の弱点もこの案件で直す場合は A です。

**Assessment**

A を選択しました (推奨は C でした)。補足はありません。[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他) の A により、この案件の IPC はプロセス間ロックを使いません。所有者限定の指定は、IPC のためではなく、ロック ファイルの権限の弱点を公開 API で直せるようにする変更としてこの案件で行います。選択肢の記載どおり、既存の 2 か所 (`trace_file.c` のローテーションのロックと、`sample_filter_share_region.c` の共有領域のロック) は 0 を渡します。どちらも、ロックで守る対象 (ログ ファイル、`cplat_mmap` の領域のファイル) を所有者限定で作っておらず、ロックだけを所有者限定にする理由がないため、0 は対象と矛盾しません (`trace_file.c` の `open_file` は `CPLAT_FILE_OPEN_OWNER_ONLY` を指定しません)。

所有者限定の作成の内容は、既存の決定から一意に決まると判断しました。Linux は `CPLAT_FILE_OPEN_OWNER_ONLY` と同じくモード 0600 で作成し、作成後に 0600 へ設定し直して確かめます (`crt/file.c` の 163〜193 行目)。Windows は [Q-006](#q-006-所有者限定の-dacl-の許可対象) の A (実行ユーザー、`SY`、`BA` に統一) と [Q-008](#q-008-セキュリティ記述子の構築方式) の A (バイナリの ACL) により、継承しない DACL で 3 者に `FILE_ALL_ACCESS` を許可します (ロック ファイルはファイルのため、ファイルの許可と同じです)。

一方、次の 3 点は回答から一意に決まらないため、新しい Q で確かめます。既存のロック ファイルが所有者限定でない場合の扱い ([Q-022](#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い))、ディスクリプターの受け渡しでの所有者限定の扱い ([Q-023](#q-023-ディスクリプターから開くロックの所有者限定の扱い))、`flags` の未定義のビットの扱い ([Q-024](#q-024-ロックの-flags-の未定義のビットの扱い)) です。Q-019 の選択そのものは明確なため、解決済みとします。反映先は LADR-004 です。

**Related**

[Q-004](#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-007](#q-007-windows-の二重起動の排他の方式)、[Q-017](#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-022](#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](#q-024-ロックの-flags-の未定義のビットの扱い)

### Q-020 識別子権限が 2 の 32 乗以上の SID を Windows が拒否した場合の扱い

**Status**

解決済み

**Question**

[Q-010](#q-010-bl-020-を扱う案件と確認の形) の恒久テストで、Windows が識別子権限 2^32 以上の合成 SID の作成 (`AllocateAndInitializeSid`) または文字列化 (`ConvertSidToStringSidW`) を拒否した場合、`cplat_account_id_to_string` の書式とテストをどう扱いますか。

**Context**

- **経緯と背景**: [Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い) は「出力が異なった場合」を扱い、Context で「Windows が 2^32 以上の権限を拒否すると分かった場合は、この Q とは別の Q で扱いを確認します」としていました。最終仕様はこの場合を未確定としています (最終仕様の 58 行目と 271 行目)。まだ Windows で実測していません。
- **用語**: 識別子権限は、SID の文字列 `S-1-<識別子権限>-<下位の権限>...` の 2 番目の値で、48 ビットです。2^32 以上の値は、MS-DTYP 2.4.2.1 の文法で `"0x" 12HEXDIG` (16 進 12 桁) と書きます (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c92a27b1-c772-4fa7-a432-15df5f1b66a1)。公式に定義された識別子権限は、すべて 2^32 未満です。
- **確かめた事実**:
    - cplat は 2^32 以上を `0x` と小文字の 16 進 12 桁で書きます ([account_id.c](../../../prod/libsrc/cplat/account/account_id.c) の 363〜383 行目)。
    - cplat の中での往復のテストが 2 件あります ([accountIdTest.cc](../../../test/src/libcplatTest/account/accountIdTest/accountIdTest.cc) の 1030 行目 (2^32、`S-1-0x000100000000-5`) と 1055 行目 (2^40))。
    - Wine には、Microsoft の実装が 2^32 - 1 を超える値を扱えないという趣旨のコメントがあります (Q-011 の Context。公式の資料ではありません)。
- **各案の具体例**:

```cpp
// 案 A (推奨): 書式は MS-DTYP の文法のまま。テストは OS の結果で比較の基準を選び、どちらの経路かを出力する
if (AllocateAndInitializeSid(&authority, 1, 5, 0, 0, 0, 0, 0, 0, 0, &sid) &&
    ConvertSidToStringSidW(sid, &os_text))
{
    // OS の出力 (UTF-8 に変換) と cplat_account_id_to_string の出力の全体を比べる
    RecordProperty("sid_reference", "os");
}
else
{
    // MS-DTYP の文法による期待値 "S-1-0x000100000000-5" と比べる
    RecordProperty("sid_reference", "grammar");
}
```

```text
案 B: cplat も 2^32 以上の識別子権限を CPLAT_ERR_INVALID_ARGUMENT で拒否する (from_string と to_string)。
      accountIdTest.cc の 1030 行目と 1055 行目の往復のテストを、拒否を確かめるテストに改める。
```

```text
案 C: Windows での実測まで保留する。実測の結果に応じて A か B を改めて確かめる。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) cplat の現行の書式 (MS-DTYP 2.4.2.1) を保ちます。恒久テストは、OS が変換できれば OS の出力と、拒否すれば文法による期待値と比べ、どちらの経路かを結果に出します。
- ➖ B: cplat も 2^32 以上の識別子権限を `CPLAT_ERR_INVALID_ARGUMENT` で拒否します (`accountIdTest.cc` の 1030 行目と 1055 行目のテストを改めます)。
- ➖ C: Windows での実測まで保留します。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:53:32 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 公式の文法との一致と、実測の結果に左右されない仕様の確定を優先しました。  
理由: SID の文字列の書式は MS-DTYP が定めており、Windows の実装が一部の値を扱えなくても、cplat の出力は文法として正しいままです。A なら、実測の前に仕様とテストを確定でき、どちらの結果でもテストが成り立ちます。B は、文法上は正しい SID を cplat だけが受け付けなくなり、既存の往復のテストを壊します。C は、最終仕様の未確定を実装の後まで残します。  
重要な制約: A のテストは、OS の結果で比較の基準が変わります。`app/cplat/docs/platform-abstraction-guideline.md` の「非対応環境のテストはテストそのものを無視する」とは異なり、テスト自体は両方の経路で成否を判定します。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-010](#q-010-bl-020-を扱う案件と確認の形) の A (恒久テストの追加) と [Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い) の A (OS の出力に合わせる) に、OS が拒否した場合の扱いを加えるもので、矛盾しません。OS が変換できた場合は Q-011 の A のとおり OS の出力に合わせ、拒否した場合は MS-DTYP 2.4.2.1 の文法による期待値と比べます。反映先は LADR-005 です。

**Related**

[Q-010](#q-010-bl-020-を扱う案件と確認の形)、[Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い)

### Q-021 ソケットの接続相手の関数の配置の見直し

**Status**

解決済み

**Question**

解決済みの [Q-004](#q-004-接続相手の関数と所有者限定の生成の配置) で共通の `net/socket.h` に置くと決めた `cplat_socket_get_peer_account` を、Linux 専用のヘッダーへ移しますか。

**Context**

- **経緯と背景**: Q-004 は A (操作の対象のカテゴリに置き、`cplat_socket_get_peer_account` は `cplat/net/socket.h`) で解決済みです。その後、[Q-002](#q-002-windows-のトランスポートの構成) の B により、Windows の `cplat_ipc` は名前付きパイプだけを使うことになりました。最終仕様は、この関数の Windows の実装を「ローカル ソケットの相手の取得には対応せず、`CPLAT_ERR_UNSUPPORTED` を返す」としています (最終仕様の 89〜90 行目)。[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準) の Context も、同じ結果を予告していました。この Q は、解決済みの Q-004 の見直しです。
- **見直しの理由**:
    - cplat の `net` は IPv4 のソケットだけを作ります ([socket.h](../../../prod/include/cplat/net/socket.h) の 4 行目と 114 行目)。Windows では、この関数に渡せるローカル ソケットが cplat の中にないため、常に `CPLAT_ERR_UNSUPPORTED` になります。
    - `app/cplat/docs/platform-abstraction-guideline.md` の 292〜296 行目は、「公開面そのものが片側専用である場合は、ヘッダー全体を `PLATFORM_*` で囲います」と定めています。実質的に Linux だけで働く関数を共通のヘッダーに置くと、この原則と食い違います。
    - Linux では、`cplat_ipc` が作る `AF_UNIX` のソケットの記述子を `cplat_socket` (`intptr_t`、socket.h の 82 行目) として渡せます。
- **前例**: Linux 専用の公開ヘッダーには `cplat/runtime/process_priority_linux.h` があり、関数名に `_linux` を含みます (例: `cplat_process_priority_linux_set_policy`)。名前付きパイプの関数は、Windows にしかない対象のため、新設の `cplat/net/named_pipe_windows.h` に `cplat_named_pipe_*` の名前で置きます。
- **各案の具体例**:

```c
/* 案 A: 決定どおり共通の socket.h に置く。Windows は常に CPLAT_ERR_UNSUPPORTED */
/* cplat/net/socket.h */
CPLAT_EXPORT int CPLAT_API cplat_socket_get_peer_account(cplat_socket sock, cplat_account_kind kind,
                                                         cplat_account_id *id_out, cplat_error *detail_out);
```

```c
/* 案 B (推奨): Linux 専用のヘッダーに置く。named_pipe_windows.h と対称 */
/* cplat/net/socket_linux.h (新設。ヘッダー全体を PLATFORM_LINUX で囲う) */
#if defined(PLATFORM_LINUX)
CPLAT_EXPORT int CPLAT_API cplat_socket_linux_get_peer_account(cplat_socket sock, cplat_account_kind kind,
                                                               cplat_account_id *id_out, cplat_error *detail_out);
#endif /* PLATFORM_LINUX */
```

**Answer**

選択方式: 単一選択

- ➖ A: 決定どおり、共通の `net/socket.h` に `cplat_socket_get_peer_account` を置きます。
- ✅ B: (推奨) Linux 専用の `cplat/net/socket_linux.h` に `cplat_socket_linux_get_peer_account` として置きます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 17:53:32 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: B  
優先した基準: cplat の規範 (片側専用の公開面はヘッダー全体で限定する) と、両 OS の対称を優先しました。  
理由: B では、接続相手の取得は Linux の `socket_linux.h` と Windows の `named_pipe_windows.h` の 2 つの OS 専用ヘッダーに分かれ、どちらも呼べば必ず働く関数になります。共通の `socket.h` は `account.h` を取り込む必要がなくなり、Q-004 の Context にある既存の依存 (`base/` と `clock/` だけ) が保たれます。A は、Windows で必ず失敗する関数を共通面に置くことになります。  
重要な制約: B を選ぶと、Q-004 の A の一部 (`cplat/net/socket.h` への配置) を改めます。最終仕様の公開ヘッダーの一覧、exportTest の `CPLAT_EXPORT_TABLE_COMMON` への登録 (最終仕様の 224 行目)、mock_cplat も Linux 専用の扱いに改めます。

**Assessment**

B を選択しました (推奨の案です)。補足はありません。解決済みの [Q-004](#q-004-接続相手の関数と所有者限定の生成の配置) の A のうち、ソケットの接続相手の関数の配置 (`cplat/net/socket.h`) だけを改め、Linux 専用の `cplat/net/socket_linux.h` に `cplat_socket_linux_get_peer_account` として置きます。Q-004 の「操作の対象のカテゴリ (`net`) に置く」は保たれ、[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準) の A (接続のハンドルを基準にする) とも矛盾しません。共通の `socket.h` は `account.h` を取り込まなくなります。exportTest は Linux の `CPLAT_EXPORT_TABLE_PLATFORM` に登録し、mock_cplat も Linux 専用の扱いにします。反映先は LADR-003 です。

**Related**

[Q-002](#q-002-windows-のトランスポートの構成)、[Q-003](#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-004](#q-004-接続相手の関数と所有者限定の生成の配置)

### Q-022 所有者限定で開く既存のロック ファイルが所有者限定でない場合の扱い

**Status**

解決済み

**Question**

`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を指定した `cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` で、指定したパスにすでにあるロック ファイルが所有者限定でない場合、どう扱いますか。

**Context**

- **経緯と背景**: [Q-019](#q-019-プロセス間ロックへの所有者限定の指定) の A で、2 つの open に所有者限定の指定を加えることになりました。ロック ファイルは、同じロックに参加する複数のプロセスが同じパスを開くため、多くの呼び出しは既存のファイルを開きます。前例の `CPLAT_FILE_OPEN_OWNER_ONLY` は新規作成 (`CPLAT_FILE_OPEN_CREATE_NEW`) との併用が必須で、既存のファイルを開く場合がありません ([file.h](../../../prod/include/cplat/crt/file.h) の 57〜65 行目)。このため、既存のファイルの扱いに前例がありません。
- **確かめた事実**:
    - Linux は `open(identity, O_RDWR | O_CREAT | O_CLOEXEC, 0666)` で、作成と既存のファイルを区別せずに開きます ([sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) の 32 行目と 1204 行目)。Windows は `CreateFileU(..., OPEN_ALWAYS, ...)` です ([sync_windows.c](../../../prod/libsrc/cplat/sync/sync_windows.c) の 930 行目と 975 行目)。
    - `cplat_file_open` の所有者限定は、作成した後に Linux では `fstat` で権限ビットが 0600 かつ所有者が実効ユーザーであることを、Windows では DACL を読み直して確かめ、確かめられない場合は作成したファイルを削除して失敗を返します ([file.c](../../../prod/libsrc/cplat/crt/file.c) の 163〜193 行目と 332〜344 行目)。
    - 2 つの open は `detail_out` を持たず、現在の結果コードは `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_OUT_OF_MEMORY`、`CPLAT_ERR_UNKNOWN` です ([sync.h](../../../prod/include/cplat/sync/sync.h) の 361〜378 行目)。
- **起こりうる場面**: 所有者限定の指定を加える前の版や、指定なしで開いたほかのプロセスが作ったロック ファイル (Linux で 0644 など) が残っている場合と、ほかのユーザーが同じパスに先にファイルを作った場合です。
- **各案の具体例** (いずれも、新規に作成した場合は Linux で 0600、Windows で実行ユーザー、`SY`、`BA` だけを許可する継承しない DACL で作り、作成後に確かめます):

```text
案 A (推奨): 開いた記述子またはハンドルで確かめ、所有者限定でなければファイルを変えずに失敗する
  Linux:   fstat で、通常のファイル、所有者が実効ユーザー、グループとその他の権限ビットがすべて 0 を確かめる
  Windows: 所有者が実行ユーザーで、DACL が継承せず実行ユーザー、SY、BA の許可だけであることを確かめる
  満たさない場合: ファイルを閉じて CPLAT_ERR_PERMISSION_DENIED。ファイルは削除も変更もしない
  利用者への影響: 古い権限のロック ファイルが残っていると、利用者が削除するまで開けない
```

```text
案 B: 自分が所有者なら権限を所有者限定へ直してから確かめ、ほかのユーザーが所有者なら失敗する
  Linux:   所有者が実効ユーザーなら fchmod(fd, 0600)。所有者が異なれば CPLAT_ERR_PERMISSION_DENIED
  Windows: 所有者が実行ユーザーなら SetSecurityInfo で DACL を置き換える。所有者が異なれば CPLAT_ERR_PERMISSION_DENIED
  利用者への影響: 古い権限のロック ファイルは自動で直る。指定なしで同じファイルを開いている
                  ほかのユーザーのプロセスがあれば、権限を直した後は開き直せなくなる
```

```text
案 C: 新規に作成した場合だけ保護し、既存のファイルは確かめずに開く
  利用者への影響: 互換性は最も高いが、ほかのユーザーが先に作ったファイルでもロックに参加でき、所有者限定を保証できない
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 開いた記述子またはハンドルで確かめ、所有者限定でなければファイルを変えずに `CPLAT_ERR_PERMISSION_DENIED` を返します。
- ➖ B: 自分が所有者なら権限を所有者限定へ直してから確かめ、ほかのユーザーが所有者なら `CPLAT_ERR_PERMISSION_DENIED` を返します。
- ➖ C: 新規に作成した場合だけ保護し、既存のファイルは確かめずに開きます。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 18:23:50 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (指定したときは必ず所有者限定を保証する) と、`cplat_file_open` の所有者限定の「確かめて、満たさなければ失敗する」形との一致を優先しました。  
理由: A は、パスではなく開いた記述子とハンドルで確かめるため、確かめた後にファイルを差し替えられる隙がありません。ほかのプロセスが使っているファイルを書き換えないため、失敗の影響は呼び出したプロセスだけに留まります。B は古いファイルを自動で直せますが、ほかのプロセスが開いているファイルの権限をライブラリが黙って変えます。C は、所有者限定を指定しても保証されない場合が残ります。現在、所有者限定を指定する製品の利用者はなく (既存の 2 か所は 0 を渡します)、A の「古いファイルが残ると開けない」影響を受ける利用者はいません。  
重要な制約: A と B では、2 つの open の結果コードに `CPLAT_ERR_PERMISSION_DENIED` が加わります。ファイル システムが権限を保持できない場合の結果コード (`cplat_file_open` は `CPLAT_ERR_UNSUPPORTED`) も、同じに扱う前提です。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-019](#q-019-プロセス間ロックへの所有者限定の指定) の A と [Q-006](#q-006-所有者限定の-dacl-の許可対象) の A (実行ユーザー、`SY`、`BA`) に整合します。所有者限定を指定した open は、新規に作成した場合も既存のファイルを開いた場合も、開いた記述子またはハンドルで確かめます。Linux は通常のファイル、所有者が実効ユーザー、グループとその他の権限ビットがすべて 0 であること、Windows は所有者が実行ユーザーで、DACL が継承せず実行ユーザー、`SY`、`BA` の許可だけであることです。満たさない場合はファイルを閉じて `CPLAT_ERR_PERMISSION_DENIED` を返し、ファイルは削除も変更もしません。推奨の重要な制約のとおり、ファイル システムが権限を保持できない場合は `cplat_file_open` と同じ `CPLAT_ERR_UNSUPPORTED` とします。

回答から一意に決まる細部として、次の 2 点を最終仕様に記載します。Linux で新規に作成した場合は、`cplat_file_open` と同じく umask で狭まったモードを `fchmod` で 0600 にそろえてから確かめます (既存のファイルには `fchmod` を呼びません)。Windows で新規に作成する場合は、昇格したプロセスでも所有者の確認を満たすよう、セキュリティ記述子の所有者に実行ユーザーの SID を設定します。2 つの open の結果コードには `CPLAT_ERR_PERMISSION_DENIED` と `CPLAT_ERR_UNSUPPORTED` が加わります。反映先は LADR-004 です。

**Related**

[Q-019](#q-019-プロセス間ロックへの所有者限定の指定)、[Q-006](#q-006-所有者限定の-dacl-の許可対象)、[Q-023](#q-023-ディスクリプターから開くロックの所有者限定の扱い)

### Q-023 ディスクリプターから開くロックの所有者限定の扱い

**Status**

解決済み

**Question**

所有者限定で開いたロックをエクスポートしたディスクリプターから、`cplat_interprocess_lock_import_descriptor` と `cplat_interprocess_rwlock_import_descriptor` で開く場合、所有者限定をどう扱いますか。

**Context**

- **経緯と背景**: [Q-019](#q-019-プロセス間ロックへの所有者限定の指定) の A で open に `flags` を加えますが、ディスクリプターを経由する経路の扱いは決まっていません。
- **確かめた事実**:
    - インポートは、ディスクリプターから identity (ロック ファイルのパス) だけを取り出し、open と同じ内部関数でパスを開き直します ([sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) の 773〜795 行目、[sync_windows.c](../../../prod/libsrc/cplat/sync/sync_windows.c) の 590〜610 行目)。ファイルがなければ作成します。
    - ディスクリプターの形式は、マジック、版 (現在 1)、種別、バックエンド、1 バイトの予約 (offset 7)、identity の長さ、8 バイトの予約 (offset 12〜19)、identity です。予約は「書き出しは 0、読み込みは検査しない」です ([sync_descriptor.h](../../../prod/include_internal/cplat/sync/sync_descriptor.h) の 11〜21 行目と 33 行目)。
    - エクスポートとインポートの製品の利用者はなく、利用者は `syncTest` と mock_cplat、exportTest だけです。
- **各案の具体例**:

```text
案 A (推奨): ディスクリプターに flags を記録し、インポートでも同じ flags で開く
  offset 7 の予約を flags に使い、版を 2 に上げる (版 1 のディスクリプターは CPLAT_ERR_VERSION_MISMATCH)
  インポートは、所有者限定なら Q-022 の確認と、作成時の保護をそのまま行う
```

```text
案 B: ディスクリプターは変えず、インポートは常に flags を 0 として開く (現行の動作のまま)
  所有者限定で作ったロックでも、インポート側は確かめずに参加する。ファイルが消えていれば保護なしで作る
```

```text
案 C: インポートに flags の引数を加え、呼び出し側が指定する (ディスクリプターは変えない)
  cplat_interprocess_lock_import_descriptor(descriptor, descriptor_size, flags, lock)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) ディスクリプターに `flags` を記録し (offset 7 の予約を使い、版を 2 に上げる)、インポートでも同じ `flags` で開きます。
- ➖ B: ディスクリプターは変えず、インポートは常に `flags` を 0 として開きます。
- ➖ C: インポートに `flags` の引数を加え、呼び出し側が指定します。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 18:23:50 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (ロックを受け渡しても保護が落ちない) と、ディスクリプターが「同じロックを開く手段」として自己完結することを優先しました。  
理由: A では、受け取った側がエクスポートした側と同じ保護でロックに参加し、保護の指定を受け渡しの途中で失いません。版を上げるため、記録した `flags` を読まない古い実装が黙って保護なしで開くこともありません。B は、所有者限定で作ったロックに、受け取った側が確かめずに参加し、ファイルが消えていれば保護なしで作り直します。C は、受け渡しの両側で指定を合わせる責任を利用側に負わせます。  
重要な制約: A は、ディスクリプターの形式の変更です (製品の利用者はありません)。`sync_descriptor.h` の形式の説明と、`syncTest` の形式と版の検査を改めます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-019](#q-019-プロセス間ロックへの所有者限定の指定) の A と [Q-022](#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い) の A に整合し、インポートでも所有者限定の確認と作成時の保護がそのまま働きます。ディスクリプターの版を 2 に上げ、offset 7 を `flags` に使います。版 1 のディスクリプターは `CPLAT_ERR_VERSION_MISMATCH` です。プロセス間ロックと読み書きロックは同じ形式を共有するため、両方に適用します。

回答から一意に決まる細部として、版 2 のディスクリプターの `flags` に定義していないビットがある場合は、現行のインポートが種別とバックエンドの値の不一致を `CPLAT_ERR_CORRUPT_DESCRIPTOR` とする扱い (`prod/libsrc/cplat/sync/sync_descriptor.c` の 116〜118 行目、`sync_descriptor.h` の「それ以外のフォーマット不正時」) に合わせ、`CPLAT_ERR_CORRUPT_DESCRIPTOR` とします。エクスポートは open で検査済みの `flags` だけを書くため、正しく作ったディスクリプターでは起こりません。offset 12〜19 の予約は「書き出しは 0、読み込みは検査しない」のままです。変更は `sync_descriptor.h`、`sync_descriptor.c` の内部 API (エクスポートは `flags` を受け取り、インポートは `flags` を返す) と、その利用箇所 (`sync_linux.c`、`sync_windows.c`、`test/libsrc/stub_cplat/stub_sync_descriptor.c`、`syncDescriptorTest`、`syncTest`) に及びます。反映先は LADR-004 です。

**Related**

[Q-019](#q-019-プロセス間ロックへの所有者限定の指定)、[Q-022](#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)

### Q-024 ロックの flags の未定義のビットの扱い

**Status**

解決済み

**Question**

`cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` の `flags` に、定義していないビットが含まれる場合、どう扱いますか。

**Context**

- **経緯と背景**: [Q-019](#q-019-プロセス間ロックへの所有者限定の指定) の A で `unsigned int flags` を加えますが、`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` 以外のビットの扱いは決まっていません。
- **cplat の前例**:
    - 拒否する: `cplat_regex` の作成 (「未定義のビットの指定は `CPLAT_ERR_INVALID_ARGUMENT`」、[regex.h](../../../prod/include/cplat/regex/regex.h) の 135 行目)、起動ユーザーの指定の `flags` ([process.h](../../../prod/include/cplat/runtime/process.h) の 273 行目)、この案件の `cplat_named_pipe_create` ([Q-018](#q-018-名前付きパイプの作成関数の引数) の A の重要な制約)。
    - 拒否しない: `cplat_file_open` は負値だけを `CPLAT_ERR_INVALID_ARGUMENT` とし、未定義のビットは検査しません ([file.h](../../../prod/include/cplat/crt/file.h) の 129 行目)。
- **各案の具体例**:

```c
/* 案 A (推奨): 拒否する */
ret = cplat_interprocess_lock_open("app.lock", 0x00000002U, &lock);
/* → CPLAT_ERR_INVALID_ARGUMENT。ファイルを開かない */
```

```c
/* 案 B: 無視する */
ret = cplat_interprocess_lock_open("app.lock", 0x00000002U, &lock);
/* → CPLAT_OK。flags が 0 の場合と同じに開く */
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `CPLAT_ERR_INVALID_ARGUMENT` を返し、ファイルを開きません。
- ➖ B: 無視し、定義したビットだけを解釈します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 18:23:50 JST 以前 (検討用 Markdown の更新時刻)

**Recommendation**

推奨: A  
優先した基準: 安全 (将来加える保護の指定が、古い実装で黙って無視されない) と、同じ案件の `cplat_named_pipe_create` との一致を優先しました。  
理由: A では、新しいフラグを使う利用側が古い libcplat と組み合わさった場合も、保護のない成功ではなく引数の誤りとして検出できます。近年の cplat の `flags` (regex、起動ユーザーの指定、名前付きパイプ) も拒否する形です。B は、`cplat_file_open` と同じ形ですが、誤ったビットの指定に気付けません。  
重要な制約: A では、ロックの open の引数の検査に 1 項目が加わり、`syncTest` に未定義のビットのテストを加えます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。[Q-018](#q-018-名前付きパイプの作成関数の引数) の A (`cplat_named_pipe_create` の未定義のビットは `CPLAT_ERR_INVALID_ARGUMENT`) と同じ扱いで、[Q-019](#q-019-プロセス間ロックへの所有者限定の指定) の A と矛盾しません。`cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` は、`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` 以外のビットがあれば、ファイルを開く前に `CPLAT_ERR_INVALID_ARGUMENT` を返します。反映先は LADR-004 です。

**Related**

[Q-018](#q-018-名前付きパイプの作成関数の引数)、[Q-019](#q-019-プロセス間ロックへの所有者限定の指定)

### Q-025 Windows のサーバーが接続相手を確かめる時点

**Status**

解決済み

**Question**

Windows の名前付きパイプのサーバーは、接続してきた相手が自分と同じユーザーかを、いつ確かめますか。

**Context**

- **経緯と背景**: 実装の計画を作る中で見つかりました。最終仕様は、サーバーが相手のユーザーを知る方法を `ImpersonateNamedPipeClient` (一時的に相手のユーザーとして振る舞い、その間に相手の識別子を読む OS の関数) と定めています。公式の文書では、この関数は、パイプから最後に読んだデータの相手を対象とし、データを読む前に呼ぶとエラー 1368 になる場合があります。最終仕様は、確かめる時点を定めていません。
- **根拠資料**: [ImpersonateNamedPipeClient](https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient)、[システム エラー コード 1300 から 1699](https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--1300-1699-)
- **接続できる別のユーザー**: パイプの権限の設定により、接続できるのは、本人、LocalSystem、Administrators だけです。確かめるのは、このうち本人以外を拒否するためです。

```text
案 A: Linux は、いままでどおり、接続を受け付けた時点で確かめる。
      Windows は、相手が最初の 1 バイトを送った後、要求の内容を解釈する前に確かめる。
      別のユーザーの要求は処理せず、応答も返さない。
      ただし、別のユーザーが何も送らずにいると、時間切れ (既定 30 秒) まで、最大 128 の接続の枠を 1 つ使う。

案 B: Windows も、接続を受け付けた時点で確かめる。
      別のユーザーはすぐに切断される。
      データを読む前に使えない環境があると、その環境では、本人の接続もすべて拒否される。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) Windows では、最初の 1 バイトを読んだ後、要求を解釈する前に確かめる。
- ➖ B: 両方の OS で、接続を受け付けた時点で確かめる。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-24 19:03:47 JST (ファイルの最終保存日時)

**Recommendation**

推奨: A  
優先した基準: 確実に動くことを優先しました。  
理由: A は、公式の文書で保証された使い方だけになります。B が失敗した場合は、Windows の IPC がまったく使えなくなります。A の弱点は接続の枠を一時的に使われることだけで、それができるのは管理者の権限を持つユーザーに限られます。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。検証機での結果 (いまの cplat のクライアントの指定では読む前でも成功し、ほかの指定ではエラー 1368) とも矛盾しません。反映先は LADR-003 です。

### Q-026 相手のユーザーとしての振る舞いを解除できない場合

**Status**

解決済み

**Question**

相手のユーザーとしての振る舞いを解除する OS の関数が失敗したとき、どうしますか。

**Context**

- **経緯と背景**: [Q-025](#q-025-windows-のサーバーが接続相手を確かめる時点) の方法では、識別子を読んだ直後に、`RevertToSelf` で元のユーザーに戻ります。最終仕様は「識別子の取得に失敗したときも解除する」と定めていますが、解除そのものが失敗した場合を定めていません。
- **根拠資料**: [RevertToSelf](https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-reverttoself)。失敗した場合は、相手のユーザーのまま動き続けるため、プロセスを終了すべきとされています。

```text
案 A: プロセスを異常終了させる。
      公開関数の説明に、この場合は戻らないことを書く。
      呼び出し元が、呼ぶ前から別のユーザーとして振る舞っていた場合は、終わりに元の状態へ戻す。戻せなければ、同じく異常終了する。

案 B: 失敗の結果コードを返す。
      呼び出し元が結果を見落とすと、そのスレッドは、相手のユーザーのまま処理を続ける。
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) プロセスを異常終了させる。
- ➖ B: 失敗の結果コードを返す。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-24 19:03:47 JST (ファイルの最終保存日時)

**Recommendation**

推奨: A  
優先した基準: 安全を優先しました。  
理由: 公式の文書の指示に従います。cplat は、同期の部品が続行できない場合にもプロセスを異常終了させていて、扱いがそろいます。この失敗は、通常の動作では起きません。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。検証機で、控えたトークンを `SetThreadToken` で戻せることを確かめており、呼び出し元が先に別のユーザーとして振る舞っていた場合の扱いも実現できます。反映先は LADR-003 です。

### Q-027 custom_dir の区切り文字の違いの扱い

**Status**

解決済み

**Question**

Windows で、`custom_dir` に指定したパスの区切り文字 (`\` と `/`) の違いを、同じ場所とみなしますか。

**Context**

- **経緯と背景**: この案件で、Windows の IPC の方式は、Unix ドメイン ソケットから名前付きパイプに変わります。いまの方式は、`custom_dir` の `\` を `/` にそろえてから使います。名前付きパイプの方式は、そろえずに、文字列から接続先の名前を作ります。最終仕様は、この違いに触れていません。

```text
例: サーバーが custom_dir に C:\work、クライアントが C:/work を指定した場合

いま:   接続できる
案 A:   接続できる (名前を作る前に、区切りを / にそろえる)
案 B:   接続できない (別の名前になり、CPLAT_ERR_NOT_FOUND)
```

- 大文字と小文字の違いと、末尾の区切り文字の有無は、いまと同じく、どちらの案でも別の場所として扱います。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 区切り文字を `/` にそろえ、同じ場所とみなす。
- ➖ B: そろえずに、別の場所として扱う。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-24 19:03:47 JST (ファイルの最終保存日時)

**Recommendation**

推奨: A  
優先した基準: いま接続できる使い方を保つことを優先しました。  
理由: パスを利用者がコマンドごとに入力する場合、区切り文字の違いは起こりやすく、接続できない原因にも気付きにくいためです。変更は、名前を作る前に文字を置き換える処理だけです。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。ほかの回答と矛盾しません。反映先は LADR-002 です。

### Q-028 16 進で書かれた識別子権限の読み取りの範囲

**Status**

解決済み

**Question**

Windows のユーザーなどの識別子 (SID) を文字列から読み取るとき、16 進で書かれた部分を、何桁まで受け付けますか。

**Context**

- **経緯と背景**: SID の文字列は `S-1-<識別子権限>-...` の形です。識別子権限が 2^32 以上の場合だけ、16 進で書きます。[Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い) で、Windows と出力が違えば Windows に合わせると決めました。Windows 11 LTSC 24H2 の検証機で確かめると、実際に違っていました。
- **決まっていること**: 出力は Windows に合わせ、先頭の 0 を付けず、大文字にします。
- **決まっていないこと**: いまの `cplat_account_id_from_string()` は、16 進をちょうど 12 桁のときだけ読み取ります。出力だけを直すと、自分が出した文字列を読めなくなります。
- **影響する範囲**: 公式に定義された識別子権限は、すべて 2^32 未満です。実際の SID で、この書式が使われることは、まずありません。

```text
識別子権限が 0x000100000000 の SID

いまの cplat の出力:      S-1-0x000100000000-5
Windows の出力 (実測):    S-1-0x100000000-5      ← 今後の cplat の出力

案 A: 0x の後の 1 から 12 桁を読み取る。上の 2 つも、S-1-0x5-18 のような短い書式も読める (Windows と同じ範囲)。
案 B: 9 から 12 桁だけを読み取る。上の 2 つは読める。S-1-0x5-18 は、いまと同じく拒否する。
```

- どちらの案でも、大文字と小文字を区別せず、13 桁以上は拒否します。

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 1 から 12 桁を読み取る (Windows と同じ範囲)。
- ➖ B: 9 から 12 桁だけを読み取る。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-24 19:03:47 JST (ファイルの最終保存日時)

**Recommendation**

推奨: A  
優先した基準: Windows の OS の関数と同じ結果になることを優先しました。  
理由: 出力を Windows に合わせると決めたので、読み取りも同じ範囲にすると、Windows やほかの道具が受け付ける文字列を、cplat も受け付けます。いま読める文字列は、すべて読めるままです。B は、変更の範囲がわずかに小さくなります。

**Assessment**

A を選択しました (推奨の案です)。補足はありません。出力を Windows に合わせる [Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い) の決定と合います。反映先は LADR-005 です。

**Related**

- [Q-011](#q-011-sid-の書式が-windows-と異なる場合の扱い)、[Q-020](#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)
