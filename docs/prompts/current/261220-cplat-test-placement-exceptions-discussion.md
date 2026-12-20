<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-20 08:52:00 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-test-placement-exceptions-overview.md` (削除あり)
下流文書: `261220-cplat-test-placement-exceptions-lightadr.md`、`261220-cplat-test-placement-exceptions-design.md`、`261220-cplat-test-placement-exceptions-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。最新版を読み直し、上流の `overview.md` がある場合はその `← **CURRENT**` から、なければ未回答・未解決の Q から再開します。
-->

# 261220 cplat テスト配置の例外解消 検討

## 明確化のための確認項目

### Q-001 ファイル識別子の試験場所

**Status**

解決済み

**Question**

`file_id.c` の直接試験をどこに集めますか。

**Context**

[fileTest](../../../test/src/libcplatTest/crt/fileTest/makepart.mk#L2) と [pathIdentityTest](../../../test/src/libcplatTest/crt/pathIdentityTest/makepart.mk#L2) の 2〜4 行、[fileIdTest](../../../test/src/libcplatTest/crt/fileIdTest/makepart.mk#L2) の 2〜3 行が同じソースを指定しています。  
[統合テスト](../../../test/src/integration/trace/traceFileIntegrationTest/makepart.mk#L6) の 6〜13 行は `ADD_SRCS` です。  
[fileIdTest.cc](../../../test/src/libcplatTest/crt/fileIdTest/fileIdTest.cc#L61) の 61〜167 行は比較、196〜507 行は両 OS の取得を直接試験します。  
案 B は [配置と命名の規則](../../../../../framework/testfw/docs/how-to-test.md#L88) の 88〜99、115〜118 行と [先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L15) の 15 行に反します。

案 A の例

```text
fileIdTest → file_id.c、fileTest → file.c、pathIdentityTest → path_identity.c
```

案 B の例

```text
現行の 3 か所で TEST_SRCS に file_id.c を指定
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `fileIdTest` だけで直接試験します。
- ➖ B: 3 か所での指定を例外として残します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:50:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 試験対象と計測場所の一致  
理由: 内部関数の直接試験がすでにそろっています。  
公開 API の確認は呼び出し元に残し、内部関数の OS 呼び出しの確認を切り分けます。

**Assessment**

A を選択しました。補足はありません。`file_id.c` の試験は `fileIdTest` だけで行い、`fileTest` と `pathIdentityTest` の `TEST_SRCS` から `file_id.c` を外します。ほかの 2 つのディレクトリで `file_id.c` の処理をどう扱うかは、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) で決めます。

**Related**

[Q-002](#q-002-疑似-fd-を使う取得試験)、[Q-003](#q-003-windows-のパス照会)、[Q-004](#q-004-識別子の補足試験)

### Q-002 疑似 FD を使う取得試験

**Status**

解決済み

**Question**

`fileTest` でハンドルからの識別子取得をどう再現しますか。

**Context**

[fileTest.cc](../../../test/src/libcplatTest/crt/fileTest/fileTest.cc#L355) の 355〜451 行では `kFakeFd` の `fstat` とパスの `stat` を制御し、公開 API で一致と不一致を確かめます。  
[fileFailureInjectionTest.cc](../../../test/src/libcplatTest/crt/fileTest/fileFailureInjectionTest.cc#L99) の 99〜120 行は `EBADF` の伝達を確認します。  
[file.c](../../../prod/libsrc/cplat/crt/file.c#L605) の 605 行から [file_id.c](../../../prod/libsrc/cplat/crt/file_id.c#L33) の 33 行に進みます。  
[テスト構成](../../../../../framework/testfw/docs/how-to-test.md#L7) の 7、93〜98 行によると `ADD_SRCS` には override が効きません。  
疑似 FD のまま実装を移すだけでは実 OS に渡るため、両案とも避けます。

案 A の例

```text
fileTest: TEST_SRCS := $(MYAPP_DIR)/prod/libsrc/cplat/crt/file.c
fileIdFake.c (配置は共有の有無で決定): kFakeFd → volume 11、index 22。失敗時は EBADF を記録
fileIdTest: fstat の引数と失敗を確認
```

案 B の例

```text
fileTest で ADD_SRCS += $(MYAPP_DIR)/prod/libsrc/cplat/crt/file_id.c。実ファイルを開き、失敗には閉じた実 FD を使用
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 内部関数を代替し、公開 API の結果を照合します。
- ➖ B: 実 FD を用意して依存実装を呼びます。
- ✅ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 深掘りしてほしいのですが、FD を得る関数、FD を用いる関数はテスト コードの外部であるのであれば、ADD_SRCS ではなくテスト対象の外部は mock にするとか、testfw の mock を利用するのが方針かと思います。

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:50:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 疑似値の隔離と失敗の再現性  
理由: 実 FD は再利用される可能性があります。  
案 A では `cplat_internal_file_id_from_handle` と同じ翻訳単位にある `cplat_internal_file_id_equals` も解決する必要があります。  
代替実装と `file_id.c` の二重定義を避け、比較自体は直接試験します。

**Assessment**

C を選択し、補足で「FD を得る関数と FD を使う関数がテストの対象の外にあるなら、`ADD_SRCS` で取り込むのではなく、対象の外は mock にするか、testfw の mock を使うのが方針ではないか」と、深掘りを求めました。この方針に沿って掘り下げた選択肢を [Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) で確認します。[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) で A (`mock_cplat` に 2 つの内部関数の mock を足し、各テストが `ON_CALL` で既定の動作を設定する) が選ばれたため、解決済みにしました。反映先は LADR-002 です。

**Related**

[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法)、[Q-001](#q-001-ファイル識別子の試験場所)、[Q-003](#q-003-windows-のパス照会)、[Q-005](#q-005-識別子の代替実装の共有)、[Q-014](#q-014-本番コードの変更範囲)

### Q-003 Windows のパス照会

**Status**

解決済み

**Question**

`pathIdentityTest` で Windows の識別子照会をどう制御しますか。

**Context**

[pathIdentityTest.cc](../../../test/src/libcplatTest/crt/pathIdentityTest/pathIdentityTest.cc#L535) の 535〜560 行は `CreateFileW` と `GetFileInformationByHandleEx` を各 2 回確認します。  
656 行と 691 行からの 2 件は失敗時の詳細エラー、`CloseHandle`、`same` の保持も確認します。  
[path_identity.c](../../../prod/libsrc/cplat/crt/path_identity.c#L158) の 158 行は取得を委譲し、[file_id.c](../../../prod/libsrc/cplat/crt/file_id.c#L63) の 63 行が照会します。  
単純な `ADD_SRCS` 化では [テスト構成](../../../../../framework/testfw/docs/how-to-test.md#L7) の 7 行により後者の期待が効きません。

案 A の例

```text
Windows のみ内部関数の代替で取得失敗を返す。通常時は実ハンドルで照会。Linux は ADD_SRCS に file_id.c
```

案 B の例

```text
両 OS で内部関数を代替し、パスごとの識別子をテストから設定。実ファイルの関係は別途統合テストで確認
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) Windows だけ取得結果を制御します。
- ➖ B: 両 OS で識別子を設定します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 実ファイルの同一性を確かめる範囲  
理由: [同じファイルを指す各種パス](../../../test/src/libcplatTest/crt/pathIdentityTest/pathIdentityTest.cc#L162) の 162〜386 行では、実ファイルを使ってハード リンクなどの関係を確かめます。  
案 A の通常経路では実ハンドルだけを使い、失敗時は OS に渡しません。  
両案とも照会の引数と回数は `fileIdTest` に移し、呼び出し元では委譲回数と後始末を確認します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-001](#q-001-ファイル識別子の試験場所)、[Q-002](#q-002-疑似-fd-を使う取得試験)、[Q-005](#q-005-識別子の代替実装の共有)、[Q-014](#q-014-本番コードの変更範囲)

### Q-004 識別子の補足試験

**Status**

解決済み

**Question**

`fileIdTest` に補足するケースをどの基準で選びますか。

**Context**

既存の `results/all_tests/file_id.c.gcov.md` で実行回数が正の行を照合しました。  
[fileIdTest](../../../test/src/libcplatTest/crt/fileIdTest/results/all_tests/file_id.c.gcov.md#L37) の 37〜139 行にある 16 行は [fileTest](../../../test/src/libcplatTest/crt/fileTest/results/all_tests/file_id.c.gcov.md#L37) の 14 行と [pathIdentityTest](../../../test/src/libcplatTest/crt/pathIdentityTest/results/all_tests/file_id.c.gcov.md#L122) の 6 行をすべて含みます。  
これは既存の Linux の結果で、Windows の裏付けには使えません。  
[fileIdTest.cc](../../../test/src/libcplatTest/crt/fileIdTest/fileIdTest.cc#L442) の 442、475 行には Windows の失敗試験があります。

案 A の例

```text
既存の EBADF 試験 (236 行) と移動元の期待を照合し、不足した確認や行だけ追加
```

案 B の例

```text
既存の EBADF 試験と別に、移動元の fstat 失敗ごとにケースを追加
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 不足した確認と実行行だけ補います。
- ➖ B: 移動元ごとに独立したケースを追加します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 確認内容を保ちながら重複を抑えること  
理由: 同じ行を通っても引数や回数が一致するとは限りません。  
既存の計測だけで追加不要とは決めず、変更前後の比較で外れた行は [配置規則](../../../../../framework/testfw/docs/how-to-test.md#L90) の 90〜91 行に従って補います。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-003 です。

**Related**

[Q-001](#q-001-ファイル識別子の試験場所)、[Q-010](#q-010-変更前後の比較基準)

### Q-005 識別子の代替実装の共有

**Status**

取り下げ

**Question**

両方の呼び出し元で代替実装を使う場合、どこまで共有しますか。

**Context**

[file.c](../../../prod/libsrc/cplat/crt/file.c#L684) の 605、684 行と [path_identity.c](../../../prod/libsrc/cplat/crt/path_identity.c#L79) の 79、158 行は取得と比較を共用します。  
[既存の共有例](../../../test/src/libcplatTest/net/socketWatchTest/makepart.mk#L20) の 20〜23 行では親を `INCDIR` に指定し、[socketTestSupport.h](../../../test/src/libcplatTest/net/socketTestSupport.h#L1) の 1〜12 行で宣言をまとめています。  
[共有規則](../../../../../framework/testfw/docs/how-to-test.md#L101) の 101〜113 行では共通 C ソースの複製を認めていません。

案 A の例

```text
crt/support/fileIdFake.c を両方の ADD_SRCS に指定。crt/fileIdTestSupport.h を INCDIR で参照
```

案 B の例

```text
fileTest/fileIdFake.c は固定値、pathIdentityTest/pathIdFake.c は実ハンドルを扱い、共通の宣言だけ親に置く
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) 共通の処理を親の補助ディレクトリに置きます。
- ➖ B: 処理が異なる場合は別々に実装します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

**Recommendation**

推奨: A  
優先した基準: 代替実装の重複防止  
理由: 比較や詳細エラーの扱いを一度に修正できます。  
用途が異なる処理まで共通化すると実ハンドルと疑似値を取り違えるおそれがあります。  
両方で使わない場合は利用側だけに置きます。

**Assessment**

[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) で、テストの側に代わりの実装を置かず `mock_cplat` の mock を使うこと (A) が決まり、共有する代わりの実装がなくなったため、この Q を取り下げました (Q-015 の重要な制約に、A のときは不要になると記載していました)。

**Related**

[Q-002](#q-002-疑似-fd-を使う取得試験)、[Q-003](#q-003-windows-のパス照会)

### Q-006 端末処理の直接試験の振り分け

**Status**

解決済み

**Question**

端末処理を直接確かめるケースを既存の 3 か所にどう組み込みますか。

**Context**

[共通](../../../test/src/libcplatTest/prompt/promptPlatformTest/makepart.mk#L1) の 1 行、[Linux](../../../test/src/libcplatTest/prompt/promptLinuxTest/makepart.mk#L6) の 6〜7 行、[Windows](../../../test/src/libcplatTest/prompt/promptWindowsTest/makepart.mk#L3) の 3〜4 行ですでに各ソースを指定しています。  
[pinnedPromptTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc#L394) の 394〜607、1175〜1309、1761〜2144 行は寸法、raw モード、文字入力を扱います。  
[pinnedPromptCoverageTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCoverageTest.cc#L38) の 38〜106 行では端末判定、既定の 80 列 24 行、シグナルの確認が混在し、1357 行からは Windows の端末判定もあります。  
[共通処理](../../../prod/libsrc/cplat/prompt/prompt_platform.c#L19) の 19〜49 行が判定と寸法の補正を担います。

案 A の例

```text
promptPlatformTest.cc に判定と寸法補正、promptLinuxTest.cc に ioctl・SIGWINCH・poll、promptWindowsTest.cc にコンソール照会と UTF-8 の 4 バイト。raw の OS 操作は各 OS 側
```

案 B の例

```text
同じ振り分けで各ディレクトリに別ファイルを追加 (例 promptWindowsInputTest.cc)。既存ケースとは独立して移す
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 既存ケースと確認単位で照合し、不足分を既存ファイルに組み込みます。
- ➖ B: 元のケース単位で移せるものは別ファイルに残します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 重複の抑制と元の期待の追跡  
理由: [共通の既存試験](../../../test/src/libcplatTest/prompt/promptPlatformTest/promptPlatformTest.cc#L52) の 52〜111 行でも寸法と端末判定を確認しています。  
統合時は同じ条件、期待値、呼び出し回数を対応付けます。  
画面の再描画や履歴は `pinnedPromptTest` に残します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-007](#q-007-端末の代替実装の範囲)、[Q-008](#q-008-linux-の内部状態の操作)、[Q-009](#q-009-実際の入力待ちを解除する試験)、[Q-010](#q-010-変更前後の比較基準)

### Q-007 端末の代替実装の範囲

**Status**

解決済み

**Question**

`pinnedPromptTest` の端末操作をどの実装で再現しますか。

**Context**

[promptPlatformFake.c](../../../test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c#L32) の 32〜71 行は 4 関数を改名し、共通の 1 本と OS 別の 1 本 (`prompt_linux.c` または `prompt_windows.c`) を取り込みます。  
82〜128 行では失敗や入力列を指定しない経路で改名先を呼びます。  
たとえば 32 行で `#define prompt_platform_enter_raw dependency_enter_raw` としてから、34 行で `prompt_platform.c` を取り込みます。  
現状の維持は [テスト構成](../../../../../framework/testfw/docs/how-to-test.md#L98) の 98〜99 行に反します。  
[既存の別の代替実装](../../../test/src/libcplatTest/prompt/promptTest/promptPlatformFake.cc#L77) の 77〜124 行には [pinned_prompt.c](../../../prod/libsrc/cplat/prompt/pinned_prompt.c#L268) の 268、359、726、1680 行が使う初期化、破棄、停止、取消判定がありません。  
[モックの宣言](../../../test/include/mock_cplat.h#L2578) に `prompt_platform_*` のメソッドはなく、そのまま `ON_CALL` には指定できません。

案 A の例

```text
pinnedPromptTest/promptPlatformFake.c を専用の代替に置換。入力列、寸法の変化、取得・復元結果、画面ごとの取消状態を設定
例: test_pinned_prompt_input_results(results, count) → 入力列を消費後に PROMPT_PLATFORM_EOF
```

案 B の例

```text
prompt/support/ に共通部分を抽出して promptTest と共有。停止処理は pinnedPromptTest に追加
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 固定表示用の代替実装を独立させます。
- ➖ B: 通常のプロンプトと代替実装を共有します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 通常のプロンプトへの影響の限定  
理由: 案 B は入力列の重複を減らせますが、両テストの設定と初期化に影響します。  
案 A でも [補助手順](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTestSupport.h#L57) の 57〜98 行の OS 呼び出しの期待は OS 側に移し、各ケースの開始時に代替の状態を初期化します。  
同名の実装を `ADD_SRCS` に加えると定義が重複します。

**Assessment**

A (固定表示用の代わりの実装を独立させる) が選ばれ、補足はありません。ただし、[Q-002](#q-002-疑似-fd-を使う取得試験) の補足では「試験の対象の外は mock にするか、testfw の mock を使う」方針が示され、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) では代わりの実装 (fake の .c) ではなく `mock_cplat` の mock が選ばれました。端末の 4 関数 (`prompt_platform_*`) を代わりの実装で置き換えるのか、mock で置き換えるのかが、この 2 つの回答から一意に決まらないため、[Q-016](#q-016-端末の内部関数を置き換える手段) で確認します。

[Q-016](#q-016-端末の内部関数を置き換える手段) で B (`mock_cplat` に端末の内部関数の mock を足し、状態はテスト側の補助手順に持つ) が選ばれたため、解決済みにしました。置き換えの手段は mock とし、A の「固定表示用に独立させる」は、`promptTest` の代わりの実装と共有せず `pinnedPromptTest` 専用の補助手順を持つ、という意味で生かします。反映先は LADR-004 です。

**Related**

[Q-016](#q-016-端末の内部関数を置き換える手段)、[Q-006](#q-006-端末処理の直接試験の振り分け)、[Q-008](#q-008-linux-の内部状態の操作)、[Q-009](#q-009-実際の入力待ちを解除する試験)、[Q-012](#q-012-配置規則の走査範囲)、[Q-014](#q-014-本番コードの変更範囲)

### Q-008 Linux の内部状態の操作

**Status**

解決済み

**Question**

リサイズ通知とパイプ生成失敗を操作する補助関数をどこに残しますか。

**Context**

[promptPlatformFake.c](../../../test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c#L41) の 41〜66 行は Linux 実装の静的変数を直接操作します。  
[pinned_prompt.inject.c](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinned_prompt.inject.c#L400) の 400〜435 行も端末関数を呼んでいます。  
[prompt_linux.inject.h](../../../test/src/libcplatTest/prompt/promptLinuxTest/prompt_linux.inject.h#L13) の 13〜30 行には対応する操作があり、[失敗試験](../../../test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxFailureTest.cc#L191) の 191〜210 行は `pipe2` のフラグを確認します。  
`promptPlatformFake.c` の 65 行の三項演算子も [共通規範](../../../../general/docs/coding-guideline.md#L4432) の 4432〜4438 行に反します。  
案 B は [差し込みの規則](../../../../../framework/testfw/docs/how-to-test.md#L107) の 107、225〜226 行に反し、別の翻訳単位から静的変数にも届きません。

案 A の例

```text
promptLinuxTest で test_prompt_set_pipe2_fn を使用。固定表示側は init_cancelable が失敗したときの create の戻り値を確認
```

案 B の例

```text
pinnedPromptTest にも prompt_linux.inject.c と .h を複製
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) Linux 固有の操作を既存の 1 組に集約します。
- ➖ B: 固定表示側にも差し込みを置きます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 静的変数の所有元と試験場所の一致  
理由: [元の失敗試験](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc#L2185) の 2185〜2195 行の公開 API の確認は分離できます。  
端末専用の宣言と定義を対で整理し、画面内部の操作は残します。  
[共通規範](../../../../general/docs/coding-guideline.md#L4432) の 4432〜4438 行に従い、変更するコードの三項演算子は `if` 文などに直します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-006](#q-006-端末処理の直接試験の振り分け)、[Q-007](#q-007-端末の代替実装の範囲)

### Q-009 実際の入力待ちを解除する試験

**Status**

解決済み

**Question**

別スレッドから実 FD の入力待ちを解除する確認をどこで行いますか。

**Context**

[pinnedPromptTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc#L2263) の 2263〜2341 行は部分入力と破棄後の標準入力を、2350〜2453 行は ESC 待ち、履歴、復元失敗の優先を確認します。  
2391、2425 行で `tcsetattr` を制御するため、実装を `ADD_SRCS` に移すだけでは同じ失敗を注入できません。  
即座に取消を返す代替だけでは待ちの解除を確認できません。

案 A の例

```text
promptLinuxTest で実パイプと別スレッドを使い read_line と read_char_nb の待ちを解除。固定表示側は取消後の空文字列、履歴、復元失敗を確認
```

案 B の例

```text
test/src/integration/prompt/pinnedPromptIntegrationTest で公開 API から実パイプの待ちを解除。端末の失敗注入は単体試験に分離
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 実 FD の確認を Linux 側に移します。
- ➖ B: 公開 API からの実 FD の確認を統合テストに追加します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 実際の待ちを残しながら OS 操作を制御できること  
理由: [Linux 実装](../../../prod/libsrc/cplat/prompt/prompt_linux.c#L225) の 225、274〜288、404 行で停止と読み取りを直接扱えます。  
案 A では公開 API から実 FD までを一度に通す保証が分かれます。  
その経路自体が必要なら案 B が適します。  
[統合テストの規則](../../../../../framework/testfw/docs/how-to-test.md#L238) の 238〜245 行に従い、案 B では `TEST_SRCS` を宣言せず、実端末を制御できない経路は単体試験で補います。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-006](#q-006-端末処理の直接試験の振り分け)、[Q-007](#q-007-端末の代替実装の範囲)、[Q-010](#q-010-変更前後の比較基準)

### Q-010 変更前後の比較基準

**Status**

解決済み

**Question**

確認内容と実行行を保ったことをどの粒度で判定しますか。

**Context**

[先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L102) の 102〜108 行には名前の組、`results.md`、実行行集合、配置の比較があります。  
[現在の指定](../../../test/src/libcplatTest/prompt/pinnedPromptTest/makepart.mk#L2) の 2〜7 行で計測対象は `pinned_prompt.c` だけです。  
既存の `pinnedPromptTest/results/all_tests/` でも本番の `*.c.gcov.md` はその 1 本だけで、取り込んだ 3 本の別計測は確認できません。

案 A の例

```text
元のスイート名とケース名 → 分割先と各期待。Linux でソース別に変更前の実行行の和集合 ⊆ 変更後の実行行
```

案 B の例

```text
案 A に加え、元の各ケースの実行行を対応する移動先ごとに比較
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) ケース別の確認内容とソース別の実行行を照合します。
- ➖ B: 実行行もケースごとに照合します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 分割後の確認の追跡と計測の再現性  
理由: 分割すると同じ行を別ケースで通すことがあります。  
案 A でも未分割の概要、状態、手順、確認と件数は照合し、分割や追加は対応表に残します。  
変更直前の結果が欠ける場合は、実行が許可された段階で基準を取得します。  
未計測の行を 0 件とはみなしません。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-004](#q-004-識別子の補足試験)、[Q-006](#q-006-端末処理の直接試験の振り分け)、[Q-009](#q-009-実際の入力待ちを解除する試験)、[Q-011](#q-011-両-os-の受入確認)、[Q-012](#q-012-配置規則の走査範囲)

### Q-011 両 OS の受入確認

**Status**

解決済み

**Question**

両 OS での受入に CI 成功まで求めますか。

**Context**

[先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L97) の 97〜111 行では局所確認と CI を分けています。  
[Linux 側](../../../test/src/libcplatTest/prompt/promptLinuxTest/makepart.mk#L2) の 2 行では Windows のビルドを除外し、[Windows 側](../../../test/src/libcplatTest/prompt/promptWindowsTest/makepart.mk#L1) の 1〜4 行によると Linux では実装が空になります。

案 A の例

```text
Linux/GCC と Windows/MSVC の変更先で全件成功、新規警告なし。加えて両 OS の CI も成功
```

案 B の例

```text
両 OS の変更先の全件成功と新規警告なしで受入。CI は別途確認
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 両 OS の CI 成功も条件にします。
- ➖ B: 両 OS の局所結果までを条件にします。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: OS 固有の分岐と利用側への影響の検出  
理由: 案 A は対象外の失敗を切り分ける時間も必要です。  
今回はビルドとテストを実行しません。  
後日の全体テストは費用を説明して確認を受け、Git の書き込みや CI の起動も今回の回答だけでは行いません。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-005 です。

**Related**

[Q-010](#q-010-変更前後の比較基準)

### Q-012 配置規則の走査範囲

**Status**

解決済み

**Question**

変更後に `app/cplat/test` 全体でどの違反を検出しますか。

**Context**

[現在の直接取り込み](../../../test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c#L34) は 34、40、68 行の 3 件です。  
[テスト構成](../../../../../framework/testfw/docs/how-to-test.md#L98) の 98〜99 行は改名も禁じ、225〜226 行では本番側からの差し込みを説明しています。  
[先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L108) の 108 行は `TEST_SRCS` の重複も対象とします。

案 A の例

```text
全ソースの本番 .c 取り込みと改名が 0 件。全 makepart.mk の TEST_SRCS を正規化し、規定外の重複が 0 件
```

案 B の例

```text
本番 .c の取り込みと改名は全域で確認。重複は file_id.c と端末の 3 本に限定
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 取り込み、改名、重複のすべてを全域で調べます。
- ➖ B: 重複の調査だけを対象ソースに絞ります。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 別の場所に移った違反の検出  
理由: 案 A では既存の別件も見つかり得ます。  
`_IN_TEST_SRC` 条件下の正規の `.inject.c` と生成されたリンクや複製を区別し、`ADD_SRCS` は重複に数えません。  
[例外規則](../../../../../framework/testfw/docs/how-to-test.md#L217) の 217〜219 行に該当する場合は理由を照合し、別件の修正範囲は改めて確認します。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-007](#q-007-端末の代替実装の範囲)、[Q-010](#q-010-変更前後の比較基準)、[Q-013](#q-013-配置理由の記録先)

### Q-013 配置理由の記録先

**Status**

解決済み

**Question**

変更後も必要な配置理由をどこに記録しますか。

**Context**

[テスト構成](../../../../../framework/testfw/docs/how-to-test.md#L113) の 113 行では `makepart.mk` に補助ソースと代替実装の役割を記すよう求めています。  
[clockLocalRulesTest](../../../test/src/libcplatTest/clock/clockLocalRulesTest/makepart.mk#L17) の 17〜20 行は `local_time.c` を依存として取り込み、[先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L79) の 79 行は規則の試験と補足の関係を説明しています。

案 A の例

```text
各 makepart.mk に「識別子の OS 照会は fileIdTest で確認」などと記載し、代替実装に状態の初期化条件を記載
```

案 B の例

```text
案 A に加え how-to-test.md に疑似 FD と実 FD の分割例を一般化して追加
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 各テストの設定と補助コードに記録します。
- ➖ B: 共通のテスト作成手順にも例を追加します。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 共通規則と個別の理由の区別  
理由: 共通の分割方法はすでに 88〜113 行にあります。  
案 B を選ぶ場合も個別 app の実装を共通規範の根拠にせず、汎用例に限ります。  
今回の書き込み対象に正本は含みません。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-006 です。

**Related**

[Q-012](#q-012-配置規則の走査範囲)

### Q-014 本番コードの変更範囲

**Status**

解決済み

**Question**

代替実装をリンクできない場合、本番側の変更をどこまで検討しますか。

**Context**

[file_id.c](../../../prod/libsrc/cplat/crt/file_id.c#L29) の 29、53、114 行では取得と比較を同じファイルに定義しています。  
[pinned_prompt.c](../../../prod/libsrc/cplat/prompt/pinned_prompt.c#L268) の 268、726 行は端末の内部関数を呼びます。  
[先行仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#L23) の 23〜24 行では、分割が成立しない場合に作業を止めて確認します。

案 A の例

```text
test/ 内で依存を置換。定義が衝突する場合は変更箇所と未解決のシンボルを報告
```

案 B の例

```text
取得と比較を file_id.c と file_id_equals.c に分ける案を追加検討し、それぞれの直接試験を設計
```

**Answer**

選択方式: 単一選択

- ➖ A: (推奨) テスト内に限定し、成立しない場合は止めて再検討します。
- ✅ B: 内部実装の分割も設計候補に含めます。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:38:39 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: 変更が利用側に及ぶ範囲の限定  
理由: 案 B は実際の比較処理を再利用できますが、ライブラリの構成と依存先の指定にも影響します。  
どちらも公開 API の変更やテスト用の分岐追加を前提としません。

**Assessment**

B を選択しました (推奨 (A) と異なる案)。補足はありません。テストの側だけで依存を置き換えられない場合は、内部の実装の分割 (例: `file_id.c` の取得と比較を別ファイルに分ける) も設計の候補として検討します。[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) の A では `file_id.c` の 2 関数をどちらも mock にするため、`file_id.c` の分割は必要ありません。最終仕様では、分割を要する箇所があるかを確かめた結果を示します。反映先は LADR-007 です。

**Related**

[Q-002](#q-002-疑似-fd-を使う取得試験)、[Q-003](#q-003-windows-のパス照会)、[Q-007](#q-007-端末の代替実装の範囲)

### Q-015 ファイル識別子の内部関数を mock にする方法

**Status**

解決済み

**Question**

`fileTest` と `pathIdentityTest` で、試験の対象の外にある `file_id.c` の内部関数 (`cplat_internal_file_id_from_handle`、`cplat_internal_file_id_equals`) を、どの mock で置き換えますか。

**Context**

- **経緯と背景**: [Q-002](#q-002-疑似-fd-を使う取得試験) の補足で、試験の対象の外の関数は `ADD_SRCS` で取り込まず、mock にする方針が示されました。その方針で、置き換えの手段を掘り下げます。
- **事実 1 (OS の関数の mock だけでは足りない)**: `fstat` の mock は testfw の `mock_libc` にあり、`fileFailureInjectionTest.cc` が使っています。ただし testfw の OS の関数の mock は、override ヘッダーで呼び出しを差し替える仕組みのため、`TEST_SRCS` に指定したソースにだけ効きます (`framework/testfw/docs/how-to-test.md`)。`file_id.c` を `ADD_SRCS` で取り込むと、その中の `fstat` は実際の OS に渡ります。`file_id.c` を `TEST_SRCS` に入れると、[Q-001](#q-001-ファイル識別子の試験場所) の決定 (`fileIdTest` だけで試験) に反します。したがって、`fileTest` では OS の関数ではなく、`file.c` から見た外の関数 (`file_id.c` の内部関数) を置き換える必要があります。
- **事実 2 (前例)**: `mock_cplat` には、内部関数の mock の前例が 1 つあります (`cplat_internal_console_dispose_on_shutdown`、`test/libsrc/mock_cplat/console/mock_cplat_console_dispose_on_shutdown.cc`)。`MOCK_WEAK_IMPL` の弱い定義のため、実関数のソースをリンクしたテストでは実関数が優先し、リンクしないテストでは mock が使われます。
- **事実 3 (内部関数は共有ライブラリから見えない)**: libcplat は既定の可視性を hidden にしており (`makefw/makefiles/makelibsrc_c_cpp.mk`)、`cplat_internal_*` は公開されません (`nm -D` で 0 件)。そのため内部関数の mock は、ほかの mock のように「既定で実関数へ委譲する」ことができません (前例の `resolveSharedSymbolOrExit` は、呼ばれると解決に失敗して終了します)。既定の動作は、テストが `ON_CALL` で設定します。
- **各案の具体例**:

```text
案 A: mock_cplat に 2 つの内部関数の mock を足す (前例に合わせる)
  fileTest:         TEST_SRCS := file.c    (file_id.c をリンクしない)
                    ON_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeFd, _, _))
                        .WillByDefault(Invoke(... volume 11、index 22 を書く ...));
  pathIdentityTest: TEST_SRCS := path_identity.c    同じく ON_CALL で設定
  fileIdTest:       TEST_SRCS := file_id.c、testfw の fstat / GetFileInformationByHandleEx の mock で OS を制御

案 B: mock_cplat は変えず、各テスト ディレクトリに代わりの実装 (fake の .c) を置く
  fileTest/fileIdFake.c: cplat_internal_file_id_from_handle() を定義し、テストの設定した値を返す
  (2 つのディレクトリで要るなら、親の補助ディレクトリに 1 部を置き ADD_SRCS で参照)

案 C: file_id.c を ADD_SRCS で取り込み、実際の FD を使う (OS の関数の mock は効かない)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) `mock_cplat` に 2 つの内部関数の mock を足し、各テストが `ON_CALL` で既定の動作を設定する。
- ➖ B: `mock_cplat` は変えず、テストの側に代わりの実装 (fake の .c) を置く。
- ➖ C: `file_id.c` を `ADD_SRCS` で取り込み、実際の FD を使う。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 08:55:27 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: Q-002 の補足の方針 (試験の対象の外は mock にする) と、既存の mock の仕組みとの統一を優先しました。  
理由: 案 A は、内部関数の mock の前例と同じ形で、テストごとに `ON_CALL` で値や失敗を設定でき、呼び出しの引数や回数も確かめられます。案 B は fake の .c を別に保守することになり、呼び出しの確認には別の仕組みが要ります。案 C は実際の OS に頼るため、失敗の経路を再現できず、補足の方針にも合いません。  
重要な制約: 内部関数は共有ライブラリから見えないため、mock の既定の動作は実関数への委譲にできません。`ON_CALL` を設定し忘れたテストは、mock の既定の値 (0 と未設定の出力) で動きます。案 A を選んだ場合、[Q-005](#q-005-識別子の代替実装の共有) (代わりの実装の共有) は不要になります。同じ方針は、端末の処理 (`pinnedPromptTest` の `prompt_platform_*`、[Q-007](#q-007-端末の代替実装の範囲)) にも当てはまる可能性があります。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-002 です。

**Related**

[Q-001](#q-001-ファイル識別子の試験場所)、[Q-002](#q-002-疑似-fd-を使う取得試験)、[Q-005](#q-005-識別子の代替実装の共有)、[Q-007](#q-007-端末の代替実装の範囲)

### Q-016 端末の内部関数を置き換える手段

**Status**

解決済み

**Question**

`pinnedPromptTest` で、試験の対象 (`pinned_prompt.c`) の外にある端末の内部関数 (`prompt_platform_*`) を、どの手段で置き換えますか。

**Context**

- **経緯と背景**: [Q-007](#q-007-端末の代替実装の範囲) では A (固定表示用の代わりの実装を独立させる) が選ばれました。一方、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) では、同じく試験の対象の外にある内部関数を、代わりの実装 (fake の .c) ではなく `mock_cplat` の mock で置き換えることが選ばれています。端末の関数にも同じ手段を使うかを確認します。
- **事実 1**: `mock_cplat.h` には `prompt_platform_*` のメソッドがなく、現状では `ON_CALL` で設定できません ([Q-007](#q-007-端末の代替実装の範囲) の Context)。mock にする場合は、`mock_cplat` に端末の内部関数の mock を足します。`prompt_platform_*` は libcplat の外に公開されないため、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) と同じく実関数へは委譲できません。
- **事実 2**: 端末の処理は、入力の列 (キーの並び)、画面の寸法の変化、取得と復元の結果、取消の状態など、呼び出しをまたいで状態を持ちます。代わりの実装はこの状態を .c の中に持ち、mock では各テストが `ON_CALL` と `Invoke` で状態を持つ関数を設定します。
- **各案の具体例**:

```text
案 A: 代わりの実装 (Q-007 の A をそのまま適用)
  pinnedPromptTest/promptPlatformFake.c に prompt_platform_* を定義し、本番のソースは取り込まない
  test_pinned_prompt_input_results(results, count) で入力の列を設定し、消費後は PROMPT_PLATFORM_EOF

案 B: mock_cplat に prompt_platform_* の mock を足す (Q-015 と同じ手段)
  ON_CALL(mock_cplat, prompt_platform_read_key(_, _)).WillByDefault(Invoke(入力の列を順に返す関数));
  入力の列などの状態は、テスト側の補助手順 (pinnedPromptTestSupport) に持つ
```

**Answer**

選択方式: 単一選択

- ➖ A: 代わりの実装 (fake の .c) で置き換える (Q-007 の A のとおり)。
- ✅ B: (推奨) `mock_cplat` に端末の内部関数の mock を足し、状態はテスト側の補助手順に持つ。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 09:51:31 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: B  
優先した基準: Q-002 の補足の方針 (試験の対象の外は mock にする) と、Q-015 の手段との統一を優先しました。  
理由: B は、呼び出しの引数や回数を GoogleMock で確かめられ、別の .c に置き換えの仕組みを持たずに済みます。A は状態を 1 か所にまとめやすい一方、mock と別の仕組みを保守することになります。  
重要な制約: B では、状態を持つ置き換えの関数をテスト側の補助手順に書くため、補助手順のコードは A の代わりの実装と同程度になります。どちらでも、本番のソースを `#include` したり、`#define` で関数名を変えたりはしません。

**Assessment**

B を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-002](#q-002-疑似-fd-を使う取得試験)、[Q-007](#q-007-端末の代替実装の範囲)、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法)

### Q-017 端末の内部関数の宣言を mock から参照する方法

**Status**

解決済み

**Question**

`mock_cplat` に端末の内部関数 (`prompt_platform_*`) の mock を足すとき、その宣言と型 (`prompt_platform_context`) を、`mock_cplat.h` からどう参照しますか。

**Context**

- **経緯と背景**: [Q-016](#q-016-端末の内部関数を置き換える手段) で、端末の内部関数を `mock_cplat` の mock で置き換えることが決まりました。最終仕様の作成中に、宣言の置き場所が問題になりました。
- **事実 1**: 宣言と型は、モジュール私有ヘッダー `app/cplat/prod/libsrc/cplat/prompt/prompt_platform.h` にあります。`mock_cplat.h` と `test/libsrc/mock_cplat/` から `prod/libsrc/` を参照している箇所は、まだありません。
- **事実 2**: [Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) で mock にする `file_id.c` の内部関数の宣言は、内部共有ヘッダー `prod/include_internal/cplat/crt/file_id_internal.h` にあります。`prod/include_internal/cplat/prompt/` には、すでに `prompt_edit.h` があります。
- **事実 3**: `prompt_platform_context` は、OS ごとに `struct termios` や `HANDLE` などを持つ構造体です。
- **各案の具体例**:

```text
案 A: prompt_platform.h を prod/include_internal/cplat/prompt/prompt_platform.h へ移す
  mock_cplat.h は <cplat/prompt/prompt_platform.h> をインクルードする (file_id_internal.h と同じ扱い)
案 B: mock_cplat.h では前方宣言 (struct prompt_platform_context;) と関数の型だけを書き、ヘッダーは移さない
  宣言が 2 か所になり、本番の宣言を変えたときに mock 側との食い違いをコンパイラーが検出できない
案 C: mock_cplat の makepart.mk に INCDIR で prod/libsrc/cplat/prompt を足し、私有ヘッダーをそのまま参照する
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 内部共有ヘッダー (`prod/include_internal/cplat/prompt/`) へ移す。
- ➖ B: `mock_cplat.h` で前方宣言だけを使い、ヘッダーは移さない。
- ➖ C: `mock_cplat` から私有ヘッダーを `INCDIR` で参照する。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-20 11:32:29 JST 以前 (エージェントが回答を確認した時刻)

**Recommendation**

推奨: A  
優先した基準: ヘッダーの役割の規範 (ライブラリの外から参照するものは内部共有ヘッダーに置く) と、`file_id.c` の mock との統一です。  
理由: A は、宣言が 1 か所のまま mock と本番の型の一致をコンパイラが確かめられます。B は宣言が二重になります。C は、モジュール私有ヘッダーをモジュールの外から参照することになり、私有の意味がなくなります。  
重要な制約: A では、`prompt_platform.h` をインクルードしている本番のソースのインクルードの書き方も変わります。本番のコードの変更は、ヘッダーの移動とインクルードの書き方だけで、処理は変えません。

**Assessment**

A を選択しました (推奨の案)。補足はありません。ほかの回答と矛盾しないことを確かめました。反映先は LADR-004 です。

**Related**

[Q-014](#q-014-本番コードの変更範囲)、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法)、[Q-016](#q-016-端末の内部関数を置き換える手段)

### Q-018 パスの同一性のテストで識別子の比較を置き換える範囲

**Status**

解決済み

**Question**

`pathIdentityTest` で、`file_id.c` の比較関数 (`cplat_internal_file_id_equals`) を、両 OS で `mock_cplat` の mock に置き換えますか。

**Context**

- **経緯と背景**: [Q-001](#q-001-ファイル識別子の試験場所) で `pathIdentityTest` の `TEST_SRCS` から `file_id.c` を外し、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) で `file_id.c` の 2 つの内部関数を mock にすると決まりました。一方、[Q-003](#q-003-windows-のパス照会) では「Windows だけ取得結果を制御する」が選ばれています。最終仕様の作成中に、Linux の扱いが一意に決まらないことが分かりました。
- **事実 1**: `path_identity.c` は、Linux では `stat` で識別子を作り (`file_id.c` を使わない)、Windows では `cplat_internal_file_id_from_handle` で識別子を取ります。そのあと、両 OS で共通に `cplat_internal_file_id_equals` で比較します (79 行)。
- **事実 2**: Linux の `stat` は `path_identity.c` が直接呼ぶため、testfw の mock (既定は実関数へ委譲) で、実際のファイルの照会のまま試験できます。したがって、Linux で決める必要があるのは比較関数の扱いだけです。
- **事実 3**: 内部関数の mock は実関数へ委譲できないため、比較の結果は各テストが `ON_CALL` で設定します。
- **各案の具体例**:

```text
案 A: 両 OS で比較関数を mock にする
  ON_CALL(mock_cplat, cplat_internal_file_id_equals(_, _))
      .WillByDefault(Invoke(テストの補助手順の比較 (volume と index の 16 バイトを比べる)));
  Linux の stat は実関数のまま。Windows だけ取得関数 (from_handle) の結果も ON_CALL で制御する
案 B: Linux だけ file_id.c を ADD_SRCS で取り込み、実際の比較関数を使う
  Windows は案 A と同じ。OS で依存の扱いが分かれ、ADD_SRCS で取り込まない方針 (Q-002 の補足) の例外になる
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 両 OS で比較関数を mock にし、比較の処理はテストの補助手順に持つ。
- ➖ B: Linux だけ `file_id.c` を `ADD_SRCS` で取り込む。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 可能な限り、OS/言語の関数を mock 化する方式を採ることが testfw の優先事項です。これにより、将来のアプリケーション作成時にテストを組みやすくなるため。

**Recommendation**

推奨: A  
優先した基準: Q-002 の補足の方針 (試験の対象の外は mock にする) と、両 OS で同じ構成にすることを優先しました。  
理由: A では、Q-003 の「Windows だけ取得結果を制御する」は、取得の関数 (Linux は `stat` を実関数のまま、Windows は mock で制御) についての決定として、そのまま生かせます。B は OS ごとに依存の扱いが分かれ、補足の方針の例外になります。  
重要な制約: A では、比較の処理がテストの補助手順と `file_id.c` の 2 か所になります。比較そのものの正しさは `fileIdTest` で確かめます。

**Assessment**

A を選択しました (推奨の案)。補足で「可能な限り、OS や言語の関数を mock にする方式を採ることが testfw の優先事項。将来のアプリケーションの作成時にテストを組みやすくなるため」と示されました。比較関数は OS や言語の関数を呼ばない純粋な処理なので、置き換えるには `mock_cplat` の mock が要ります。一方、Linux の `stat` は testfw の mock (既定は実関数へ委譲) のまま使います。したがって、補足の方針と A は矛盾しません。[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法) と [Q-016](#q-016-端末の内部関数を置き換える手段) の内部関数の mock も、OS の関数の mock が試験の対象に届かない場合 (`ADD_SRCS` で取り込んだソースの中で呼ばれる場合) に限った手段として位置づけます。この優先事項は、最終仕様の永続的な知見の反映計画にも含めます。反映先は LADR-003 と LADR-008 です。

**Related**

[Q-001](#q-001-ファイル識別子の試験場所)、[Q-003](#q-003-windows-のパス照会)、[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法)

### Q-019 正規表現のテストに残る改名の取り込みの扱い

**Status**

解決済み

**Question**

配置規則の全件走査で見つかった、正規表現のテストの改名の取り込み (`regexUtf8Fake.cc`) を、この案件で直しますか。

**Context**

- **経緯と背景**: 最終仕様の「配置規則の全件走査」は、`#define` による本番関数の改名の取り込みが 0 件であることを受入条件にしています。既存の別件が見つかった場合は、この案件の範囲に含めるかを改めて確認すると定めています。
- **事実 1**: 走査で 1 件だけ見つかりました。`app/cplat/test/src/libcplatTest/regex/regexTest/regexUtf8Fake.cc` の 13〜15 行が、`cplat_internal_regex_utf8_decode` と `cplat_internal_regex_utf8_encode` を `_real` の名前に改名したうえで、本番の `prod/libsrc/cplat/regex/regex_utf8.cc` を直接 `#include` しています。テストは、本物の処理と失敗を返す偽の処理を、モードで切り替えています。
- **事実 2**: この案件で外した `promptPlatformFake.c` と同じ形 (本番のソースを改名して取り込む) ですが、正規表現の部分は、この案件の対象のテストには含まれていません。
- **事実 3**: この案件で決めた方式 ([Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法)、[Q-018](#q-018-パスの同一性のテストで識別子の比較を置き換える範囲)) では、内部関数は `mock_cplat` の mock に置き換え、本物の処理の確認は本物のソースを `TEST_SRCS` に持つテスト (ここでは `regexUtf8Test`) で行います。
- **各案の具体例**:

```text
案 A: この案件で直す
  regexTest は regex_utf8.cc を取り込まず、decode と encode を mock_cplat の内部関数の mock にする
  本物の変換の確認は regexUtf8Test に任せる。regexUtf8Fake.cc とモードの切り替えは消す
  受入条件の「改名の取り込み 0 件」を満たして完了できる
案 B: 別の案件に送る
  この案件の残課題一覧に記録し、受入条件の改名の取り込みの項は「既存の 1 件を除き 0 件」として完了する
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) この案件で直す。
- ➖ B: 別の案件に送る (この案件の残課題一覧に記録する)。
- ➖ C: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: なし

回答者: Tetsuo Honda  
回答日時: 2026-12-20 22:21:47 JST

**Recommendation**

推奨: A  
優先した基準: cplat を理想の最終形に保つこと、同じ形の違反を規則の新設と同じ変更で解消することを優先しました。  
理由: この案件で決めた方式をそのまま当てはめられ、改名の取り込みが cplat のテストから無くなります。B では、同じ形の違反が 1 件だけ残り、受入条件に例外を書くことになります。  
重要な制約: A は、正規表現のテストの変更と、`mock_cplat` への内部関数の mock 2 つの追加を含みます。Linux と Windows の局所テストと CI を、もう一度行います。

**Assessment**

A を選択しました (推奨の案)。補足はありません。最終仕様の「既存の別件は範囲を改めて確認する」の手続きを満たし、正規表現のテストの改名の取り込みをこの案件で解消します。方式は Q-015 と Q-018 と同じ (内部関数を mock_cplat の mock にし、本物の変換は regexUtf8Test で確かめる) で、矛盾はありません。反映先は LADR-009 です。

**Related**

[Q-015](#q-015-ファイル識別子の内部関数を-mock-にする方法)、[Q-018](#q-018-パスの同一性のテストで識別子の比較を置き換える範囲)

### Q-020 C++ の内部関数の mock を Windows で成り立たせる方法

**Status**

解決済み

**Question**

正規表現の 5 つの内部関数の mock を Windows/MSVC でも差し替えられるようにするため、どの方法をとりますか。

**Context**

- **経緯と背景**: [Q-019](#q-019-正規表現のテストに残る改名の取り込みの扱い) の方針で、agy が `regexUtf8Fake` (本番のソースの改名の取り込み) を削除し、`cplat::regex_detail` の 5 つの内部関数 (`cplat_internal_regex_utf8_decode` など) を mock_cplat の弱リンクの mock に置き換えました。Linux では、regexTest 48 件、regexUtf8Test 13 件、promptLinuxTest 28 件が成功し、警告は 0 件です。
- **事実 1**: 5 つの関数は、C++ の名前空間の中の関数です (`prod/include_internal/cplat/regex/regex_utf8.h` の 32〜98 行目)。
- **事実 2**: Windows の `MOCK_WEAK_IMPL` は、`/ALTERNATENAME:<関数名>=_mock_impl_<関数名>` と `extern "C"` で展開します (`framework/testfw/include/testfw.h` の 24〜26 行目)。MSVC の C++ の関数は、名前空間と引数の型を含む装飾名 (例: `?cplat_internal_regex_utf8_encode@regex_detail@cplat@@YA_N...`) で参照されます。このため、装飾のない名前に対する `/ALTERNATENAME` は効かず、Windows では mock に差し替わらない見込みです (Windows の実機では、まだ確かめていません)。
- **事実 3**: [Q-014](#q-014-本番コードの変更範囲) で、内部の実装の分割も設計の候補に含めると決まっています。
- **各案の具体例**:

```text
案 A: 5 つの関数を、名前空間の外の extern "C" の内部関数にする (prod の regex_utf8.h、regex_utf8.cc、regex.cc の宣言と呼び出しを変える)
      既存の C の内部関数 (prompt の内部関数など) と同じ仕組みで、Linux と Windows の両方で差し替わる
      引数の std::wstring などの参照は、extern "C" でもそのまま使える (戻り値は bool と size_t で、MSVC の C4190 に当たらない)
案 B: framework/testfw に、MSVC の装飾名で /ALTERNATENAME を指定する仕組みを設ける
      装飾名は引数の型ごとに異なり、手で書くと誤りやすい。testfw の全利用者に影響する
案 C: regexTest だけ Windows では mock を使わず、本物の関数で動かす (Windows で確かめる範囲が Linux より狭くなる)
```

**Answer**

選択方式: 単一選択

- ✅ A: (推奨) 5 つの関数を extern "C" の内部関数にする。
- ➖ B: testfw に、装飾名を指定する仕組みを設ける。
- ➖ C: Windows では regexTest に mock を使わない。
- ➖ D: その他
- ➖ X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: なし (対話での回答)

回答者: Tetsuo Honda  
回答日時: 2026-12-21 06:22:36 JST

**Recommendation**

推奨: A  
優先した基準: Linux と Windows で同じ仕組みが成り立つこと (対称な最終形) と、framework に影響を広げないことを重視しました。  
理由: A は、cplat の内部の宣言を変えるだけで、既存の mock の仕組みにそのまま乗ります。公開の ABI は変わりません (5 つの関数は内部で、共有ライブラリの外には見えません)。B は、装飾名の保守が難しく、影響が testfw の全利用者に及びます。C は、Windows で確かめる範囲を狭めます。  
重要な制約: A を選ぶ場合も、名前は `cplat_internal_` で始まる現行の名前のままにします。実装の後に、Windows の実機で mock_cplat、regexTest、regexUtf8Test を確かめます。

**Assessment**

対話の選択式の質問で A (推奨) を選択しました。補足はありません。5 つの関数を名前空間の外の extern "C" の内部関数にし、名前は `cplat_internal_` で始まる現行のまま保ちます。実装の後に、Windows の実機で mock_cplat、regexTest、regexUtf8Test を確かめます。反映先は簡易 ADR の Q-019 の決定 (正規表現のテスト) です。

**Related**

[Q-014](#q-014-本番コードの変更範囲)、[Q-019](#q-019-正規表現のテストに残る改名の取り込みの扱い)
