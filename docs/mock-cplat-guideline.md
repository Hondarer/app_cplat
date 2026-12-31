# mock_cplat の実装規則

## 対象

この文書は、`app/cplat/test/` の `mock_cplat` と `mock_cplat_ipc` を実装または変更するときの規則を示します。  
app 向け mock の一般的な配置と仕組みは [テスト チュートリアル](../../general/docs/testing-tutorial.md) と [testfw の mock](../../../framework/testfw/docs/how-to-mock.md) を参照してください。

## 構成

`mock_cplat` は、公開関数の一覧を記した表から作ります。  
関数ごとの `.cc` は置きません。

Table: mock_cplat の表

| 表 (`test/include/`) | 記す関数 | 1 行の内容 |
| --- | --- | --- |
| `mock_cplat_api_table.h` | 公開関数。次の行の関数を除く | 戻り値の型、関数名、仮引数、実引数 |
| `mock_cplat_variadic_api_table.h` | mock のメソッドの引数が、公開の宣言と異なる公開関数 | 戻り値の型、関数名、公開の仮引数、メソッドの仮引数 |
| `mock_cplat_internal_api_table.h` | 公開していない内部の関数 | 戻り値の型、関数名、仮引数、実引数、動作を設定しない場合の戻り値 |

Table: mock_cplat の表から生成する定義

| ファイル | 生成する定義 |
| --- | --- |
| `test/include/mock_cplat.h` | `delegate_real_<関数名>` の宣言、`Mock_cplat` の `MOCK_METHOD`、MSVC 用の `/INCLUDE:_mock_impl_<関数名>` |
| `test/libsrc/mock_cplat/mock_cplat.cc` | コンストラクターの `ON_CALL` |
| `test/libsrc/mock_cplat/mock_cplat_api.cc` | 公開関数の実関数への委譲と、公開関数と内部の関数の `MOCK_WEAK_IMPL` による関数ラッパー |
| `test/src/libcplatTest/exportTest/exportTest.cc` | 型の `static_assert`、期待する公開名の一覧、不一致の診断用のシグネチャ |
| `test/src/libcplatTest/mockCplatTest/mockCplatTest.cc` | 全関数の委譲、差し替え、記録の確認 |

コンパイラが使うメモリを抑えるため、`ON_CALL` の設定と関数の定義は、別のファイルで展開します。

次の関数は、表から定義を生成せず、`test/libsrc/mock_cplat/` の専用のファイルに実装します。

- `mock_cplat_variadic.cc`: 可変長引数用の表の関数
- `mock_cplat_caller.cc`: 呼び出し元の情報を渡す確保の関数
- `mock_cplat_<対象>_dispose_on_unload.cc`: トレースの出力先を、アンロードのときに破棄する内部の関数。`MOCK_WEAK_IMPL` を使わない通常の関数のため、必要なテストだけが `ADD_SRCS` で取り込めるよう、関数ごとに分けます

## 既定動作

`mock_cplat` が未注入の場合は、`delegate_real_<関数名>` で実 `libcplat` へ委譲します。  
mock 注入後の `ON_CALL` も、既定では実 `libcplat` へ委譲します。

実シンボルは `resolveSharedSymbolOrExit()` で解決します。  
ライブラリを開けない場合やシンボルが見つからない場合は、理由を標準エラーへ出力して終了します。

内部の関数は、共有ライブラリから呼べないため、委譲しません。  
動作を設定しない場合は、内部用の表に記した値を返します。  
保護の設定や相手の識別のように、動作の設定の漏れが成功に見えると危険な関数では、失敗を示す値を記します。

## 表の書き方

- 戻り値のある関数は `MOCK_CPLAT_RET`、戻り値のない関数は `MOCK_CPLAT_VOID`、戻らない関数は `MOCK_CPLAT_NORETURN` で記します。
- 仮引数の型と名前は、公開ヘッダーの宣言に合わせます。引数のない関数は、`(void)` ではなく `()` とします。
- 公開ヘッダーのパスを見出しのコメントに書き、見出しをパスの順、関数をヘッダーの宣言の順に並べます。
- OS ごとの関数は、表の末尾の `#if defined(PLATFORM_WINDOWS)` と `#elif defined(PLATFORM_LINUX)` の中に記します。
- 表は用途ごとに繰り返し展開するため、インクルード ガードを置きません。利用箇所ではマクロを定義してから表をインクルードし、展開後に `#undef` で解除します。

次の `const char *` の引数は、実引数の列で `testfw::mockTraceAddress()` の印を付けて、呼び出しの記録に中身を出力しないようにします。

- 長さを別の引数で受け取り、終端の NUL がないことがある文字列 (`cplat_regex_search()` の `text` など)
- パスワード (`cplat_account_token_windows_logon()` の `password` など)

記録の形は、[How to mock](../../../framework/testfw/docs/how-to-mock.md) の「呼び出しの記録」に従います。

## Windows のリンク保持

MSVC では、弱リンク実装を含むオブジェクトが静的ライブラリから取り込まれない場合があります。  
`mock_cplat.h` は、表に記した全関数の `/INCLUDE:_mock_impl_<関数名>` を生成し、利用側のリンクに実装を含めます。  
`#pragma` を個別の `.cc` へ重複して記載しません。

## 可変長引数

可変長引数を Google Mock のメソッドへ直接渡しません。  
書式を受け取る関数は、`va_list` を受け取る関数も含めて、書式を展開した文字列をメソッドへ渡します。  
書式を展開できない関数は、可変長引数を `va_list` でメソッドへ渡し、対応する `va_list` 版の実関数へ委譲します。

可変長引数用の表に行を加えたときは、`mock_cplat.h` の `delegate_real_<関数名>` の宣言、`mock_cplat.cc` の `ON_CALL`、`mock_cplat_variadic.cc` の実装も加えます。

## 呼び出し元の情報を渡す確保の関数

`cplat_malloc`、`cplat_malloc_zerofill`、`cplat_calloc`、`cplat_realloc`、`cplat_realloc_zerofill`、`cplat_free` には、呼び出し元の情報を受け取る関数 `mock_cplat_<func>_caller` を用意します。  
引数は、先頭にファイル名、行番号、関数名の 3 つを加えた形です。  
確保の失敗を、呼び出し元の関数名と、その関数の中の n 回目で注入する場合に使います。

- **有効化**: テストの `makepart.mk` で `DEFINES += MOCK_CPLAT_ENABLE_CALLER` を指定します。`test/include_override/cplat/crt/stdlib.h` が、テスト対象 (`TEST_SRCS`) の確保の呼び出しを `mock_cplat_<func>_caller(__FILE__, __LINE__, __func__, ...)` へ置き換えます。定義しないテストには置き換えが起きません。
- **`MOCK_METHOD`**: `Mock_cplat` の `cplat_<func>_caller` に期待値を設定します。既存の `cplat_<func>` の `MOCK_METHOD` は、シグネチャを変えずに残します。
- **既定動作**: `cplat_<func>_caller` の `ON_CALL` は、既存の `cplat_<func>` の `MOCK_METHOD` を呼びます。注入しない場合は実 `libcplat` への委譲となり、`cplat_<func>` に設定した期待値も働きます。
- **ラッパー**: `test/libsrc/mock_cplat/mock_cplat_caller.cc` に、`MOCK_WEAK_IMPL` を使わない通常の `extern "C"` 関数として定義します。製品の関数を置き換えず、テスト対象の翻訳単位から直接参照されるためです。
- **置き換えの範囲**: `ADD_SRCS` で取り込んだソースと、テストの翻訳単位には置き換えが適用されません。これらの中の確保は `cplat_<func>` を直接呼びます。

> [!IMPORTANT]
> 確保の関数の実装 (`prod/libsrc/cplat/crt/stdlib.c`) を `TEST_SRCS` に持つテストでは、`MOCK_CPLAT_ENABLE_CALLER` を定義できません。  
> 関数の定義の名前がマクロで展開され、定義が壊れるためです。

置き換えのヘッダーを新設または変更した場合は、影響するテストの `obj/` を削除してから再ビルドしてください。  
既存の依存ファイル (`.d`) が新しいヘッダーに追従しないためです。詳細は [How to mock](../../../framework/testfw/docs/how-to-mock.md) の「新設した override ヘッダーは既存の依存ファイルに反映されない」を参照してください。

## mock_cplat_ipc

`mock_cplat_ipc` は、`libcplat_ipc` の公開関数を mock 化します。  
公開関数の一覧は `test/include/mock_cplat_ipc_api_table.h` に 1 関数 1 行で記録します。  
API 表を用いた生成の共通の方法は、[第三者共有ライブラリの mock](../../general/docs/shared-library-mock-guideline.md) の「構成」を参照してください。

各行には、戻り値の型、公開関数名、仮引数、呼び出し時の実引数、Google Mock のマッチャーを記述します。  
戻り値が `int` の関数は `MOCK_CPLAT_IPC_RET`、`void` の関数は `MOCK_CPLAT_IPC_VOID` で記述します。  
表は用途ごとに繰り返し展開するため、インクルード ガードを置きません。  
展開用のマクロが未定義ならば `#error` で停止します。  
利用箇所ではマクロを定義してから表をインクルードし、展開後に `#undef` で解除します。

Table: mock_cplat_ipc の API 表から生成する定義

| ファイル | 生成する定義 |
| --- | --- |
| `test/include/mock_cplat_ipc.h` | `delegate_real_<関数名>` の宣言、`Mock_cplat_ipc` の `MOCK_METHOD`、MSVC 用の `MOCK_CPLAT_IPC_LINK_IMPL` |
| `test/libsrc/mock_cplat_ipc/mock_cplat_ipc.cc` | 実関数への委譲、`MOCK_WEAK_IMPL` による関数ラッパー、コンストラクターの `ON_CALL` |
| `test/src/libcplat_ipcTest/exportTest/exportTest.cc` | 型の `static_assert`、期待する公開名の一覧、不一致の診断用のシグネチャ |

公開関数を追加、削除、または変更する場合は、API 表の行を変更します。  
関数ごとの `.cc` は置きません。

Windows では、`test/libsrc/mock_cplat_ipc/makepart.mk` と mock を利用するテストの `makepart.mk` で `CPLAT_IPC_STATIC` を定義し、公開ヘッダーの `dllimport` を外します。  
`mock_cplat_ipc.h` は、API 表から全関数の `/INCLUDE:_mock_impl_<関数名>` を生成します。  
`MOCK_WEAK_IMPL` の `/ALTERNATENAME` だけでは静的ライブラリから実装が取り込まれないため、利用側のリンクに実装を含めます。

## 共有ライブラリの内部呼び出しへの注入

makefw で生成する共有ライブラリでは、同じ共有ライブラリの中の関数呼び出しはテストの mock を通りません。  
Windows の DLL は内部の呼び出しを DLL の中の定義へ結び付けます。  
Linux の `.so` も、makefw のリンク指定により、内部から呼ぶ公開関数を同じ `.so` の定義へ結び付けます。  
たとえば、`libcplat_ipc` の内部から呼ぶ `cplat_ipc_server_stop` は、`Mock_cplat_ipc` の呼び出し回数に含まれません。

実ライブラリ (`libcplat`) をリンクせず `mock_cplat` の既定の委譲で実関数を呼ぶテストでも、`libcplat` 内部の関数同士の呼び出しはテストの mock を通りません。  
この構成により、`libcplat` 内部のメモリ確保がテストの mock を通らず、確保の呼び出し回数が OS 間で一致します。

テスト対象のソースが呼ぶ `cplat` の関数 (例: `cplat_deadline_*`) の内部呼び出し (例: `cplat_monotonic_time_now`) に値や失敗を注入する場合は、その関数のソース (例: `prod/libsrc/cplat/clock/deadline.c`) を `ADD_SRCS` で取り込みます。  
取り込んだ関数は `mock_cplat` の弱い定義より優先されるため、その関数自体には注入できません。

Windows では、テストのソースが `Mock_cplat` を参照しない場合、`mock_cplat` のオブジェクトが静的ライブラリから取り込まれず、`ADD_SRCS` の C ソースが呼ぶ `cplat_*` が未解決になります。  
`ADD_SRCS` と `mock_cplat` を併用するテストでは、`mock_cplat.h` の取り込みに加えて、テストのソースから `Mock_cplat` を参照してください。

## 変更時の確認

- 公開関数を追加、削除、または変更した場合は、表の行を同じ変更で更新したか確認します。
- 長さを別の引数で受け取る `const char *` と、パスワードに、印を付けたか確認します。
- `mock_cplat` を変更した場合は、`test/src/libcplatTest/exportTest/` と `test/src/libcplatTest/mockCplatTest/` が成功することを確認します。
- `mock_cplat_ipc` を変更した場合は、`test/src/libcplat_ipcTest/exportTest/` と `test/src/libcplat_ipcTest/mockCplatIpcTest/` が成功することを確認します。
- `app/cplat` の局所テストを実行し、テストが成功することを確認します。
