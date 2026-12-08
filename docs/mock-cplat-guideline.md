# mock_cplat の実装規則

## 対象

この文書は、`app/cplat/test/` の `mock_cplat` を実装または変更するときの規則を示します。  
app 向け mock の一般的な配置と仕組みは [テスト チュートリアル](../../general/docs/testing-tutorial.md) と [testfw の mock](../../../framework/testfw/docs/how-to-mock.md) を参照してください。

## 既定動作

すべての関数に `delegate_real_<func>` を用意します。  
`mock_cplat` が未注入の場合は、実 `libcplat` へ委譲します。  
mock 注入後の `ON_CALL` も、既定では real delegate を呼び出します。

実シンボルは `resolveSharedSymbolOrExit()` で解決します。  
ライブラリを開けない場合やシンボルが見つからない場合は、理由を標準エラーへ出力して終了します。

## 実装箇所

- **宣言とリンク指定**: `test/include/mock_cplat.h` (`MOCK_CPLAT_LINK_IMPL`)
- **Mock クラスと既定委譲**: `test/libsrc/mock_cplat/mock_cplat.cc` (`ON_CALL`)
- **関数ラッパー**: `test/libsrc/mock_cplat/<module>/mock_cplat_<func>.cc`

関数ラッパーには `MOCK_WEAK_IMPL` を使用します。  
`WEAK_ATR` を関数へ直接付与しません。

委譲先の戻り値を受けて返す一時受けは、型を問わず `mock_ret` とします。  
`ptr`、`fp`、`handle` などの意味名や、テスト本体用の `actual_ret` は使いません。  
詳細は [How to mock](../../../framework/testfw/docs/how-to-mock.md) の「試験側の戻り値中継」を正とします。

## Windows のリンク保持

MSVC では、弱リンク実装を含むオブジェクトが静的ライブラリから取り込まれない場合があります。  
real delegate から直接参照されない関数は、`mock_cplat.h` の `MOCK_CPLAT_LINK_IMPL(func)` に追加します。

`MOCK_CPLAT_LINK_IMPL` は `/INCLUDE:_mock_impl_<func>` を生成します。  
`#pragma` を個別の `.cc` へ重複して記載しません。

## 可変長引数

可変長引数関数の `ON_CALL` は、対応する `va_list` 版へ委譲します。  
可変長引数を Google Mock のメソッドへ直接渡しません。

## 呼び出し元の情報を渡す確保の関数

`cplat_malloc`、`cplat_malloc_zerofill`、`cplat_calloc`、`cplat_realloc`、`cplat_realloc_zerofill`、`cplat_free` には、呼び出し元の情報を受け取る関数 `mock_cplat_<func>_caller` を用意します。  
引数は、先頭にファイル名、行番号、関数名の 3 つを加えた形です。  
確保の失敗を、呼び出し元の関数名と、その関数の中の n 回目で注入する場合に使います。

- **有効化**: テストの `makepart.mk` で `DEFINES += MOCK_CPLAT_ENABLE_CALLER` を指定します。`test/include_override/cplat/crt/stdlib.h` が、テスト対象 (`TEST_SRCS`) の確保の呼び出しを `mock_cplat_<func>_caller(__FILE__, __LINE__, __func__, ...)` へ置き換えます。定義しないテストには置き換えが起きません。
- **`MOCK_METHOD`**: `Mock_cplat` の `cplat_<func>_caller` に期待値を設定します。既存の `cplat_<func>` の `MOCK_METHOD` は、シグネチャを変えずに残します。
- **既定動作**: `cplat_<func>_caller` の `ON_CALL` は、既存の `cplat_<func>` の `MOCK_METHOD` を呼びます。注入しない場合は実 `libcplat` への委譲となり、`cplat_<func>` に設定した期待値も働きます。
- **ラッパー**: `test/libsrc/mock_cplat/crt/mock_cplat_<func>_caller.cc` に、`MOCK_WEAK_IMPL` を使わない通常の `extern "C"` 関数として定義します。製品の関数を置き換えず、テスト対象の翻訳単位から直接参照されるためです。
- **置き換えの範囲**: `ADD_SRCS` で取り込んだソースと、テストの翻訳単位には置き換えが適用されません。これらの中の確保は `cplat_<func>` を直接呼びます。

> [!IMPORTANT]
> 確保の関数の実装 (`prod/libsrc/cplat/crt/stdlib.c`) を `TEST_SRCS` に持つテストでは、`MOCK_CPLAT_ENABLE_CALLER` を定義できません。  
> 関数の定義の名前がマクロで展開され、定義が壊れるためです。

置き換えのヘッダーを新設または変更した場合は、影響するテストの `obj/` を削除してから再ビルドしてください。  
既存の依存ファイル (`.d`) が新しいヘッダーに追従しないためです。詳細は [How to mock](../../../framework/testfw/docs/how-to-mock.md) の「新設した override ヘッダーは既存の依存ファイルに反映されない」を参照してください。

## 実ライブラリをリンクしない構成と内部呼び出しへの注入

実ライブラリ (`libcplat`) をリンクせず `mock_cplat` の既定の委譲で実関数を呼ぶテストでは、`libcplat` 内部の関数同士の呼び出しはテストの mock を通りません。  
この構成により、Linux でも `libcplat` 内部のメモリ確保がテストの mock を通らず、確保の呼び出し回数が OS 間で一致します。

テスト対象のソースが呼ぶ `cplat` の関数 (例: `cplat_deadline_*`) の内部呼び出し (例: `cplat_monotonic_time_now`) に値や失敗を注入する場合は、その関数のソース (例: `prod/libsrc/cplat/clock/deadline.c`) を `ADD_SRCS` で取り込みます。  
取り込んだ関数は `mock_cplat` の弱い定義より優先されるため、その関数自体には注入できません。

Windows では、テストのソースが `Mock_cplat` を参照しない場合、`mock_cplat` のオブジェクトが静的ライブラリから取り込まれず、`ADD_SRCS` の C ソースが呼ぶ `cplat_*` が未解決になります。  
`ADD_SRCS` と `mock_cplat` を併用するテストでは、`mock_cplat.h` の取り込みに加えて、テストのソースから `Mock_cplat` を参照してください。

## 変更時の確認

- 公開 API の追加または削除に合わせ、宣言、`MOCK_METHOD`、`ON_CALL`、関数ラッパーを漏れなく更新したか確認します。
- real delegate と mock ラッパーのシグネチャが公開ヘッダーと一致することを確認します。
- 必要な `MOCK_CPLAT_LINK_IMPL` がヘッダーに登録されていることを確認します。
- `app/cplat` の局所テストを実行し、テストが成功することを確認します。
