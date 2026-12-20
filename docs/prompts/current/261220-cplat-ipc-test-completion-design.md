<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-20 17:26:40 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-ipc-test-completion-overview.md`、`261220-cplat-ipc-test-completion-discussion.md`、`261220-cplat-ipc-test-completion-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261220 cplat_ipc テストの補完 最終仕様

## 公開 9 関数の照合と mock の動作確認

`mock_cplat_ipc` と `exportTest` で公開関数の API 表を共有します。  
全関数の名前と型は `exportTest` で照合し、実ライブラリへの委譲と差し替えは `mockCplatIpcTest` で確認します。  
API 表を持たない `mock_libc`、`mock_libssh`、`mock_syslog`、`mock_calc`、`mock_calcbase`、`mock_porter` にも、ライブラリ単位の恒久テストを 1 つずつ追加します。  
また、makefw で生成する Linux の共有ライブラリでは、内部から呼び出す関数を同じライブラリ内の定義に結び付けます。

`mock_cplat` の API 表への移行と、`mock_cplat` の恒久テストの追加および `mock_cplat` を対象とする関数ごとのテストの削除は、同じ別の案件で実施します。  
Windows 専用ソースの条件網羅の規範制定と全 app への適用も、別の案件で実施します。  
アカウントの SID の文字列化も今回の対象外です。

### 変更するリポジトリとファイル

Table: リポジトリごとの変更対象

| リポジトリ (サブモジュール) | 変更するファイルとディレクトリ |
| --- | --- |
| `framework/makefw` | `makefiles/makelibsrc_c_cpp.mk` |
| `framework/testfw` | `test/src/mockLibcTest/` (新設)、`test/src/mockLibsshTest/` (新設)、`test/src/mockSyslogTest/` (新設)、`test/src/mockInterfacesTest/` (削除)、`libsrc/mock_syslog/mock_syslog.c` (`syslog()` の公開範囲の修正)、`docs/how-to-mock.md` |
| `app/cplat` | `test/include/mock_cplat_ipc_api_table.h` (新設)、`test/include/mock_cplat_ipc.h`、`test/libsrc/mock_cplat_ipc/`、`test/src/libcplat_ipcTest/exportTest/exportTest.cc`、`test/src/libcplat_ipcTest/mockCplatIpcTest/` (新設)、`test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsTest.cc`、`docs/mock-cplat-guideline.md` |
| `app/cjson` | `test/src/libcjsonTest/mockCjsonTest/mockCjsonTest.cc` |
| `app/porter` | `test/src/libporter/mockPorterTest/` (新設) |
| 親リポジトリ (`app/calc` はサブモジュールではない) | `app/calc/test/src/libcalcTest/mockCalcTest/` (新設)、`app/calc/test/src/libcalcbaseTest/mockCalcbaseTest/` (新設) |

製品のソース、公開ヘッダー、`exports.map` は変更しません。  
既存の mock ライブラリ (`mock_cplat_ipc` を除く) のソースも変更しません。  
新設するテスト ディレクトリの親の `makefile` は makefw のテンプレートで配下のディレクトリを走査するため、親の `makefile` は変更しません。

## mock と exportTest が共有する API 表

### 公開ヘッダーの宣言を 1 関数 1 行で記録

`app/cplat/test/include/mock_cplat_ipc_api_table.h` を新設します。  
`app/cplat/prod/include/cplat/ipc/ipc.h` の宣言に合わせ、戻り値の型、公開関数名、仮引数、呼び出し時の実引数、Google Mock のマッチャーを記述します。  
公開 API と呼び出し規約は変更しません。

Table: 戻り値別の展開マクロと対象関数

| マクロ | 戻り値 | 公開関数 |
| --- | --- | --- |
| `MOCK_CPLAT_IPC_RET` | `int` | `cplat_ipc_call`、`cplat_ipc_client_open`、`cplat_ipc_client_call`、`cplat_ipc_server_create`、`cplat_ipc_server_register_handler`、`cplat_ipc_server_start`、`cplat_ipc_server_stop` |
| `MOCK_CPLAT_IPC_VOID` | `void` | `cplat_ipc_client_close`、`cplat_ipc_server_dispose` |

同じ表を用途ごとに繰り返しインクルードするため、表にはインクルード ガードを置きません。  
展開用マクロが未定義なら `#error` でコンパイルを止めます。  
各利用箇所でマクロを定義し、展開後に `#undef` で解除します。

たとえば、停止関数の行には次の情報を記述します。

```c
MOCK_CPLAT_IPC_RET(int, cplat_ipc_server_stop, (cplat_ipc_server *server, cplat_timespan timeout, cplat_error *detail_out), (server, timeout, detail_out), (_, _, _))
```

### 宣言、リンク指定、ラッパーと既定動作の生成

次のパスは `app/cplat/test/` からの相対パスです。

Table: mock_cplat_ipc の実装の変更箇所

| ファイル | 変更内容 |
| --- | --- |
| `include/mock_cplat_ipc.h` | 表から `delegate_real_<関数名>` の宣言、`Mock_cplat_ipc` の `MOCK_METHOD`、MSVC 用の `MOCK_CPLAT_IPC_LINK_IMPL` を生成 |
| `libsrc/mock_cplat_ipc/mock_cplat_ipc.cc` | 表から実関数への委譲処理、`MOCK_WEAK_IMPL` による C API ラッパー、コンストラクターの `ON_CALL` を生成 |
| `libsrc/mock_cplat_ipc/mock_cplat_ipc_<接尾辞>.cc` | 表へ移した 9 本を削除。接尾辞は `call`、`client_open`、`client_call`、`client_close`、`server_create`、`server_register_handler`、`server_start`、`server_stop`、`server_dispose` |

実関数への委譲では、表の関数名をマクロの `#` で文字列化して `resolveSharedSymbolOrExit(kLibCplatIpcName, ...)` に渡します。  
`kLibCplatIpcName` は `"libcplat_ipc" TESTFW_SHARED_LIBRARY_EXTENSION` のままとします。  
解決した関数を `decltype(&関数名)` の型で呼び出し、ライブラリの読み込みやシンボルの解決に失敗した場合は理由を標準エラーへ出力して終了します。

ラッパーでは `TESTFW_MOCK_ACQUIRE(_mock_cplat_ipc)` で取得したガードを通して、登録済みの mock を呼び出します。  
未登録の場合は直接、登録済みで個別の動作を指定していない場合は `ON_CALL` の `Invoke` を通して実関数に委譲します。  
`int` の関数は `mock_ret` に受けた値を返し、`void` の関数は戻り値を扱いません。  
トレースはガードを解放した後に出力します。  
コンストラクターの `TESTFW_REGISTER_MOCK_INSTANCE` とデストラクターの `TESTFW_UNREGISTER_MOCK_INSTANCE` は維持します。

Windows では既存の `libsrc/mock_cplat_ipc/makepart.mk` の `CPLAT_IPC_STATIC` を維持し、mock の利用側でも定義して `dllimport` を解除します。  
ヘッダーから全 9 関数の `/INCLUDE:_mock_impl_<関数名>` を生成し、`MOCK_WEAK_IMPL` の `/ALTERNATENAME` と組み合わせて実装をリンクします。

### exportTest で型と公開シンボルの過不足を検出

`src/libcplat_ipcTest/exportTest/exportTest.cc` の `CPLAT_IPC_EXPORT_TABLE` を廃止します。  
同じ API 表を展開して、コンパイル時の型検査、期待するシンボル名の集合、不一致の診断用のシグネチャを生成します。  
実ライブラリの公開範囲を指定する `app/cplat/prod/libsrc/cplat_ipc/exports.map` は現在の 9 関数を維持します。  
`exportTest/makepart.mk` は実ライブラリの `cplat_ipc cplat` をリンクする構成を維持します。

- **型の検査** では、表の戻り値と仮引数から `CPLAT_IPC_API` を含む関数ポインター型を作ります。公開ヘッダーの `decltype(&関数名)` と一致しなければ `static_assert` でコンパイルが失敗します。
- **名前の検査** では、`testing::getActualExportNames` で `app/cplat/prod/lib/` の `libcplat_ipc.so` または `libcplat_ipc.dll` の公開名を取得します。`testing::expectExportNamesMatch` で期待値と比較し、不足と余分な名前のどちらも失敗とします。Windows では `testing::identManifestSymbolName` で得た識別データ名を期待値に加え、型検査から除きます。

> [!NOTE]
> zlib、SQLite、Lua、cJSON では、mock と `exportTest` が同じ API 表を展開しています。
> OpenSSL では認証用の `mock_openssl_auth_api_table.h` を使って関数ごとに実装を展開しており、全公開名を照合する `exportTest` はありません。
> IPC では全 9 関数を共通の表に収めます。

## mock ライブラリごとの恒久テスト

### 生成の仕組みを 1 つのテスト ディレクトリで確認

ライブラリごとに `mock<ライブラリ名>Test` を 1 つ置きます。  
この中に、生成した呼び出し経路を検証する少数のケースをまとめます。  
関数ごとの照合は API 表と `exportTest` が担い、特定の関数の委譲や差し替えだけを確認するケースは削除します。  
製品の動作を検証するために mock で失敗を注入するテストは維持します。

`app/cplat/test/src/libcplat_ipcTest/mockCplatIpcTest/` に標準の `makefile`、`makepart.mk`、`mockCplatIpcTest.cc` を追加します。  
`makepart.mk` では `LIBS += mock_cplat_ipc` とし、実 `cplat_ipc` を同時にリンクしません。  
Windows では `CPLAT_IPC_STATIC` を定義します。  
テストの翻訳単位で `<testfw.h>` と `<mock_cplat_ipc.h>` をインクルードし、公開 API を通して動作を確かめます。

Table: mockCplatIpcTest で確認する呼び出し経路

| 条件 | 期待する動作 |
| --- | --- |
| `Mock_cplat_ipc` を生成しない | 実共有ライブラリを動的に開き、公開関数が受け取った引数を実関数に渡して実行結果を返す |
| `Mock_cplat_ipc` を生成し、動作を個別に指定しない | 既定の `ON_CALL` から実関数に委譲し、同じ入力で未登録時と同じ結果を得る |
| `EXPECT_CALL` で動作を指定する | 指定した引数と回数で mock が呼ばれ、実関数への委譲を経ずに指定した動作と結果を得る |

### API 表のない 6 つの mock ライブラリの恒久テスト

API 表を持たない mock では、表からの生成はありません。  
恒久テストは、各 mock の既存の呼び出し経路 (未登録時、既定の `ON_CALL`、`EXPECT_CALL` による差し替え) を少数のケースで確かめます。  
期待する動作は各 mock の現在の実装に合わせ、mock の動作は変更しません。  
各テスト ディレクトリには標準の `makefile`、`makepart.mk`、`<テスト名>.cc` を置きます。  
`framework/testfw` 配下のテストでは、`app/makepart.mk` が適用されないため、`makepart.mk` で `LINK_TEST = 1` と mock ライブラリの `LIBSDIR` を指定します。

Table: 追加する恒久テストと確認する呼び出し経路

| mock ライブラリ | テスト ディレクトリ | 対象 OS | 確認する呼び出し経路 |
| --- | --- | --- | --- |
| `mock_libc` | `framework/testfw/test/src/mockLibcTest/` | Linux、Windows | 置換マクロを通した呼び出しで、未登録時は実関数へ委譲する。mock の生成後は既定の `ON_CALL` から委譲し、`EXPECT_CALL` で指定した動作に差し替わる。mock に呼び出し元のファイル名、行番号、関数名が渡る |
| `mock_libssh` | `framework/testfw/test/src/mockLibsshTest/` | Linux、Windows | `USE_REAL_LIBSSH` を定義しない構成で、未登録時と既定の `ON_CALL` は偽の実装の結果を返す。`EXPECT_CALL` で指定した動作に差し替わる。mock に呼び出し元の情報が渡る |
| `mock_syslog` | `framework/testfw/test/src/mockSyslogTest/` | Linux | testfw の `startProcess` の `preload_lib` に `libmock_syslog.so` を指定して、`syslog()` を呼ぶ子プロセスを起動する。`ProcessResult` の syslog の出力に `<優先度>メッセージ` の 1 行が得られる。Windows では `SKIP_BUILD = WINDOWS` でビルドしない。makefw は共有ライブラリを `-fvisibility=hidden` でビルドするため、`mock_syslog.c` の `syslog()` に `__attribute__((visibility("default")))` を付けて公開する (処理の内容は変えない) |
| `mock_calc` | `app/calc/test/src/libcalcTest/mockCalcTest/` | Linux、Windows | 未登録時は `calc_handler` が 0 を返す。mock の生成後は既定の `ON_CALL` が `CALC_OK` を返し、`EXPECT_CALL` で指定した引数、回数、戻り値に差し替わる |
| `mock_calcbase` | `app/calc/test/src/libcalcbaseTest/mockCalcbaseTest/` | Linux、Windows | 未登録時は 0 を返す。mock の生成後は既定の `ON_CALL` により `calcbase_add` が加算結果を設定して `CALC_OK` を返し、ほかの関数は `CALC_OK` を返す。`EXPECT_CALL` で指定した動作に差し替わる |
| `mock_porter` | `app/porter/test/src/libporter/mockPorterTest/` | Linux、Windows | 実 `porter` を同時にリンクせず、未登録時は実共有ライブラリの関数へ委譲する。mock の生成後は既定の `ON_CALL` から委譲し、`EXPECT_CALL` で指定した動作に差し替わる |

`mock_libc` の恒久テストを置くため、`mock_libc` を対象とする関数ごとのテスト (`mockInterfacesTest` と `promptWindowsTest` の 1 ケース) は削除します。

### 既存の恒久テストと不足箇所

`app/*/test/libsrc/` と `framework/testfw/libsrc/` にある 14 の `mock_*` ライブラリについて、テストのリンク先、テスト名と呼び出し内容を照合しました。

Table: ライブラリ単位のテストの有無と検査対象

| mock ライブラリ | 既存のテスト | 検査対象または現状 |
| --- | --- | --- |
| `mock_zlib` | `mockZlibTest` | 実委譲、差し替え、呼び出し元情報、可変長引数、64 ビットの引数と戻り値 |
| `mock_sqlite3` | `mockSqlite3Test` | 実委譲、差し替え、呼び出し元情報、可変長引数、公開変数 |
| `mock_lua` | `mockLuaTest` | 実委譲、差し替え、呼び出し元情報、可変長引数 |
| `mock_cjson` | `mockCjsonTest` | 実委譲、差し替え、呼び出し元情報、実オブジェクトを使わない呼び出し |
| `mock_openssl` | `mockOpensslTest` | 実委譲、認証 API とマクロを介した差し替え、呼び出し元情報 |
| `mock_systemd` | `mockSystemdTest` | 登録、置換ヘッダーによる差し替え、実委譲 (Linux) |
| `mock_cplat_ipc` | なし | 今回 `mockCplatIpcTest` を追加 |
| `mock_libc` | ライブラリ単位の検査なし | 特定の関数を確認するテストが存在。今回 `mockLibcTest` を追加し、関数ごとのテストを削除 |
| `mock_libssh`、`mock_syslog`、`mock_calc`、`mock_calcbase`、`mock_porter` | なし | API 表による生成の仕組みは未導入。今回それぞれに恒久テストを追加。`mock_syslog` は Linux の `LD_PRELOAD` 用の共有ライブラリ |
| `mock_cplat` | ライブラリ単位の検査なし | 特定の関数を確認するテストが存在。恒久テストの追加と関数ごとのテストの削除は、`mock_cplat` を API 表へ移す案件で実施 |

`framework/testfw/test/src/mockInstanceTest/` は `mock_instance.h` の登録、排他制御と破棄の待ちを確認する共通テストです。  
個々のライブラリのテストとは別に維持します。

### 特定の関数の mock だけを確認するテストの削除

Table: 専用ディレクトリごと削除するテスト

| ディレクトリ | 削除するケース | 検査対象 |
| --- | --- | --- |
| `framework/testfw/test/src/mockInterfacesTest/` | `intercepts_interface_calls`、`skips_release_on_failure` | `getifaddrs`、`freeifaddrs`、`GetAdaptersAddresses` |

テスト本体、`makefile` と `makepart.mk` を削除します。  
専用の補助ソース `mock_interfaces_target.c` と `mock_interfaces_target.h` も削除します。

Table: 他のケースと同居しているためケース単位で削除するテスト

| ファイル | 削除するケース | 検査対象 |
| --- | --- | --- |
| `app/cplat/test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsTest.cc` | `readconsole_mock_uses_real_delegate` | `mock_ReadConsoleW` の未登録時と既定動作での委譲 |
| `app/cjson/test/src/libcjsonTest/mockCjsonTest/mockCjsonTest.cc` | `overrides_jsonc_parser`、`overrides_jsonc_parser_with_status` | JSONC 解析 2 関数の戻り値の個別の差し替え |

`mockCjsonTest` では、共通の差し替えを `overrides_result` で確認できます。  
JSONC のコメントや末尾カンマの解析、エラー判定など、実際の解析結果を検証するケースは残します。  
`shutdownTest` で実 OS の値と比較するケースも、製品の `relay_query_limit` を通して待機上限を検証するため残します。

`mock_cplat` を対象とする次の関数ごとのテストは、この案件では変更しません。  
`mock_cplat` を API 表へ移す案件で、`mockCplatTest` の追加とあわせて削除します。

- `app/cplat/test/src/libcplatTest/mockKeyAndAddressTest/` (`delegates_to_library`、`overrides_both_functions`)
- `app/cplat/test/src/libcplatTest/crt/stdioTest/stdioFgetsTest.cc` の `delegates_line_buffer_operations`
- `app/cplat/test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc` の `RealDelegateRejectsNullInfo`、`RealDelegateRejectsNullTable`

## Linux の共有ライブラリのリンクと影響範囲

### 同じ共有ライブラリ内の関数呼び出し

`framework/makefw/makefiles/makelibsrc_c_cpp.mk` の Linux 用の共有ライブラリのリンクに `-Wl,-Bsymbolic-functions` を追加します。  
`LIB_TYPE=shared` と `LIB_TYPE=both` の両方で、`LIBS` の指定の有無にかかわらず `.so` の生成時に適用します。  
静的アーカイブの作成、実行ファイルのリンク、Windows の設定は変更しません。

[GNU ld のオプション](https://sourceware.org/binutils/docs/ld/Options.html) に従い、共有ライブラリが自分で定義する公開関数への内部参照をその定義に結び付けます。  
これにより、Windows と同様にテスト実行ファイルの同名の mock は内部呼び出しを受けません。  
別のライブラリが定義する関数への参照や、公開シンボルの範囲は変えません。

`app/cplat/prod/libsrc/cplat_ipc/ipc_server.c` では、`cplat_ipc_server_start` の起動失敗時と `cplat_ipc_server_dispose` の終了処理で呼ぶ `cplat_ipc_server_stop` が該当します。  
`cplat_ipc_server_create` の確保失敗時に呼ぶ `cplat_ipc_server_dispose` も同じ扱いです。  
実 `libcplat_ipc` へ委譲した後のこれらの呼び出しは、テスト側の mock の呼び出し回数に含めません。

### 既存テストのリンク構成と差し替えの調査結果

`app/*/test/src/` と `framework/*/test/src/` の `makepart.mk` 290 ファイルを検索しました。  
`LIBS`、`TEST_SRCS`、`ADD_SRCS` と製品側のリンク先を、テストの `EXPECT_CALL`、`ON_CALL`、同名関数の定義、`RTLD_NEXT`、`LD_PRELOAD` の使用箇所と照合しました。  
既存の Linux ビルド成果物についても、`readelf` と `nm` で依存先、関数の再配置とテスト実行ファイルの動的シンボルを確認しました。

同じ共有ライブラリ内の呼び出しに mock が割り込むことを前提とする既存テストは、静的調査では見つかりませんでした。  
既存の `libcplat_ipc.so` では `cplat_ipc_server_stop` と `cplat_ipc_server_dispose` に動的な再配置が残っていますが、この 2 関数を mock で差し替えるテストはありません。

Table: Linux での既存テストの差し替え対象とリンクの境界

| 対象 | 調査結果 |
| --- | --- |
| `ipcServerTest`、`ipcIntegrationTest`、`orchestratorClientTest` | `mock_cplat_ipc` のリンクは全テストで 0 件。`ipcServerTest` は `ipc_server.c` を直接コンパイル。`ipcIntegrationTest` は実ライブラリを使用。`orchestratorClientTest` は実 `cplat_ipc` と `cplat` をリンクし、`mock_libc` でクライアント側の `malloc` を差し替える |
| `mockSystemdTest`、`sessionLinuxTest`、`serviceLinuxTest`、`serviceLinuxEventsTest` | `mock_systemd` と `systemd` を併用。実 `libsystemd` は makefw のリンク対象外。makefw が生成する共有ライブラリと対応する mock の直接の同時リンクは検出されず |
| `porter-config-checkTest`、`porter-trace-configTest` | `porter` が `libcplat.so` に依存。確保の失敗を注入する `cplat_malloc` や、ファイル名変更時の再試行を検査する `cplat_rename` は、テストに取り込むコマンドのソースから呼び出す |
| `porter-testTest` | `mock_porter`、`mock_cplat`、`mock_libc` を使用。既定委譲の再帰を避けるため、実 `porter` をリンクしない構成 |
| struct-meta の `fileTest`、`structMetaSampleTest`、`structMetaGenEmitTest` | `struct_meta` が `libcplat.so` に依存。`file.c` からの `cplat_fopen` と `cplat_fclose` など、取り込んだソースからの呼び出しに失敗を注入 |
| `string-catalog-library-sampleTest`、`override-sampleTest` | `samplecatalog` と `base` がそれぞれ `libcplat.so` に依存。`cplat_tracer_start` と `cplat_argparser_print_usage` は各コマンドから直接呼び出す |
| `porterSendRecvTest` | `porterSendRecvTcpAllocationFailureTest.cc` と `porterSendRecvTcpMultipathTest.cc` が同名関数を定義し、`RTLD_NEXT` で実関数を取得。`potr_service_open.c` などからの `cplat_malloc`、`cplat_free`、`cplat_socket_recv`、`cplat_decompress` は `libporter` から `libcplat` への呼び出し。割り込みの対象はライブラリをまたぐ |
| `traceFileIntegrationTest`、`etwSessionIntegrationTest` | 実 `cplat` と `ADD_SRCS` で取り込む製品ソースに同名の定義が存在。リンクする mock は `mock_libc`。イベント ログ用の代替実装は Windows 専用 |
| `overrideSampleIntegrationTest` | `LD_PRELOAD` で `libmock_syslog.so` を読み込み、外部の `syslog` を差し替える。設定による `base_calc` の変更は明示的なシンボル解決を使用 |

> [!NOTE]
> 静的調査では、実行時の呼び出し回数までは確認できません。
> `porterSendRecvTcpAllocationFailureTest` はサイズ別の確保回数と解放数を検査します。
> 同テストのソースには、`libcplat` 内で解決する確保を追跡対象から除く旨が明記されています。
> 再リンク後の結果は Linux のテスト結果で確認します。

## 正本文書とコード コメントへの反映

Table: 継続して参照する規範と実装上の注意点

| 反映先 | 記載内容 |
| --- | --- |
| `framework/testfw/docs/how-to-mock.md` | ライブラリごとに生成の仕組みを確認する恒久テストを 1 つ置く規範。全関数の照合と代表的な委譲・差し替えの検証の分担、関数ごとの専用テストを残さない方針。API 表のない mock では、未登録時、既定の `ON_CALL`、`EXPECT_CALL` による差し替えの各経路を、その mock の実装どおりに確かめること |
| `app/cplat/docs/mock-cplat-guideline.md` | 対象に `mock_cplat_ipc` を加え、`mock_cplat_ipc` の節に API 表の配置、表から生成する定義、`CPLAT_IPC_STATIC` と Windows のリンク保持、共通の生成方法として `app/general/docs/shared-library-mock-guideline.md` への参照を記載。`mock_cplat` の既存の規則は、`mock_cplat` の実装と一致する現在の記載を維持し、移行の途中であることや今後の予定は書かない |
| `app/cplat/docs/mock-cplat-guideline.md` の内部呼び出しへの注入の節 | 共有ライブラリ内の呼び出しは両 OS とも mock を通らないことと、内部の依存を差し替える場合に呼び出し元のソースをテストに取り込む方法 |
| `app/cplat/test/include/mock_cplat_ipc_api_table.h` と `mock_cplat_ipc.h` | 複数回の展開のためにインクルード ガードを置かない理由、表の各項目、Windows で実装をリンクに含める理由。旧 `CPLAT_IPC_EXPORT_TABLE` を参照するコメントを更新 |
| `framework/makefw/makefiles/makelibsrc_c_cpp.mk` | 同一共有ライブラリ内の関数呼び出しを両 OS でそろえる目的、適用するリンクの範囲、根拠の `see: https://sourceware.org/binutils/docs/ld/Options.html` |

## 実装と検証の順序

1. 最終仕様の承認後、`261220-cplat-test-placement-exceptions` の完了を確認します。`app/cplat/test/`、`app/calc/test/`、`app/porter/test/` と framework の並行作業に競合がないことを確認し、調査後に変わったリンク設定とテストを再照合します。
2. IPC の API 表を追加し、mock と `exportTest` の参照先を同時に切り替えます。関数別の実装を削除し、`mockCplatIpcTest` を追加します。
3. API 表のない 6 つの mock ライブラリに恒久テストを追加し、成功を確認します。続いて、ライブラリ単位の恒久テストと製品テストを区別し、一覧に示した関数別のテストを削除します。
4. makefw の Linux 用リンク設定を変更し、正本文書とコード コメントに規範を反映します。
5. 変更したライブラリを再ビルドして利用側を検証します。局所の結果と両 OS の CI 結果を確認し、変更による失敗を修正して該当範囲を再検証します。
6. 対策元の残課題一覧 (`app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md`) の BL-013 を対策済み、BL-017 をこの案件の残課題一覧の BL-001 への移管済みに更新します。BL-020 は `261220-cplat-account-of-peer-and-owner-security` が扱うため、この案件では状態を変えません。

## 受入条件と確認手順

### 両 OS でリンクとテスト結果を確認

Linux/GCC と Windows/MSVC で、変更を含む最も狭いディレクトリを対象に `make` と `make test` を実行します。  
実ライブラリ、mock、利用側の順にビルドし、古い共有ライブラリや削除済みの関数別オブジェクトが結果に混ざらないようにします。  
Windows 固有の確認は Windows のセッションで実施します。

Table: make と make test を実行するディレクトリ

| 順 | ディレクトリ | 対象 OS | 目的 |
| --- | --- | --- | --- |
| 1 | `app/cplat/prod/libsrc/cplat/`、`app/cplat/prod/libsrc/cplat_ipc/` | Linux、Windows | makefw の変更後の `libcplat` と `libcplat_ipc` の再リンク (`make` のみ) |
| 2 | `app/cplat/test/libsrc/mock_cplat_ipc/` | Linux、Windows | 表から生成した mock のビルド (`make` のみ) |
| 3 | `app/cplat/test/src/libcplat_ipcTest/exportTest/` | Linux、Windows | 型と公開名の照合 |
| 4 | `app/cplat/test/src/libcplat_ipcTest/mockCplatIpcTest/` | Linux、Windows | 未登録、既定委譲、差し替えの経路 |
| 5 | `app/cplat/test/src/integration/ipc/ipcIntegrationTest/` | Linux、Windows | 再リンクした実 `libcplat_ipc` を使う既存のテストの回帰 |
| 6 | `app/cplat/test/src/libcplatTest/prompt/promptWindowsTest/` | Windows | ケース削除後の残りのケース |
| 7 | `app/cjson/test/src/libcjsonTest/mockCjsonTest/` | Linux、Windows | ケース削除後の残りのケース |
| 8 | `framework/testfw/test/src/mockLibcTest/` | Linux、Windows | `mock_libc` の恒久テスト |
| 9 | `framework/testfw/test/src/mockLibsshTest/` | Linux、Windows | `mock_libssh` の恒久テスト |
| 10 | `framework/testfw/test/src/mockSyslogTest/` | Linux | `mock_syslog` の恒久テスト |
| 11 | `app/calc/test/src/libcalcTest/mockCalcTest/` | Linux、Windows | `mock_calc` の恒久テスト |
| 12 | `app/calc/test/src/libcalcbaseTest/mockCalcbaseTest/` | Linux、Windows | `mock_calcbase` の恒久テスト |
| 13 | `app/porter/prod/libsrc/porter/` | Linux、Windows | makefw の変更後の `libporter` の再リンク (Linux) と、`mockPorterTest` が委譲する実共有ライブラリの用意 (`make` のみ) |
| 14 | `app/porter/test/src/libporter/mockPorterTest/` | Linux、Windows | `mock_porter` の恒久テスト |
| 15 | `app/porter/test/src/integration/porterSendRecvTest/` | Linux | 再リンクした `libporter` と `libcplat` での確保回数と解放数の検査 |

削除した `framework/testfw/test/src/mockInterfacesTest/` は、親ディレクトリの `makefile` の走査から外れ、ビルドと実行の対象に残らないことを確認します。

Table: 実装後の確認箇所と合格基準

| 確認箇所 | 手順と合格基準 |
| --- | --- |
| makefw と実共有ライブラリ | Linux の `.so` のリンク指定を確認。`shared` と `both` の共有ライブラリに指定が付き、静的アーカイブ、実行ファイル、Windows には付かない。再リンク後の `libcplat_ipc.so` を `readelf -Wr` で調べ、内部からの `cplat_ipc_server_stop` と `cplat_ipc_server_dispose` に外部の同名関数を呼ぶための再配置が残っていない |
| `libcplat_ipcTest/exportTest` | 9 関数の型検査が成功。実際の公開名に不足も余分な名前もなく、Windows では識別データ名も一致 |
| API 表のない 6 つの mock ライブラリの恒久テスト | 各テストで、未登録時、既定の `ON_CALL`、`EXPECT_CALL` による差し替えの各ケースが、「追加する恒久テストと確認する呼び出し経路」の表の動作で成功。`mock_syslog` は Linux だけで成功し、Windows ではビルドの対象外 |
| `test/libsrc/mock_cplat_ipc` と `libcplat_ipcTest/mockCplatIpcTest` | 9 関数のラッパーと Windows 用の保持指定が同じ表から生成される。実 IPC ライブラリを同時リンクせずにリンクが成功し、両 OS で未登録、既定委譲、差し替えの各ケースが成功。Windows で実 DLL の探索と実装の取り込みを確認 |
| テストを整理した各ディレクトリ | 削除対象のケースと専用ファイルが残らず、残した製品テストとライブラリ単位のテストが成功。Windows 専用ケースは Windows で結果を確認 |
| 警告と空行 | 対象範囲の空でない `.warn` を確認し、変更による警告がない。`python3 app/general/bin/check_c_blank_lines.py <対象パス>` の指摘が追加・変更行で 0 件。変更前からある指摘は、この案件では直さず、推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md`) の案件 P06 で対処 |
| 正本文書 | 変更した各 Markdown に `text_style_jp.py --dry-run` を実行し、内容を確認してから `--in-place` を実行。規範、参照先と実装が一致 |

### framework 変更後の CI と全体テスト

makefw と testfw を変更するため、対象の変更を含む Linux と Windows の CI がともに成功したことを確認します。  
全体テストが必要と判断した場合は、対象範囲と所要時間などのコストを示し、実行前にユーザーに確認します。
