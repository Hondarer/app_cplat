---
name: create-mock-cplat-mock
description: app/cplat の mock_cplat に関数を追加・変更し、実 libcplat への既定委譲を維持します。
---

# mock_cplat の変更

`app/cplat/docs/mock-cplat-guideline.md` の「構成」と「表の書き方」を確認し、変更する関数を記す表を選んでください。

- 公開関数: `test/include/mock_cplat_api_table.h` に 1 行で記します。宣言、`MOCK_METHOD`、`ON_CALL`、実関数への委譲、関数ラッパー、Windows のリンク保持、`exportTest` の一覧は、表から作られます。関数ごとの `.cc` は追加しないでください。
- 可変長引数の関数と、書式を `va_list` で受け取る関数: `test/include/mock_cplat_variadic_api_table.h` に記し、「可変長引数」の節に従って実装を加えてください。
- 公開していない内部の関数: `test/include/mock_cplat_internal_api_table.h` に、動作を設定しない場合の戻り値とともに記します。

仮引数は、公開ヘッダーの宣言と照合してください。  
長さを別の引数で受け取る `const char *` とパスワードには、実引数の列で `testfw::mockTraceAddress()` の印を付けてください。  
表で書けない関数の呼び出し口には `TESTFW_MOCK_ACQUIRE` のガードを使用し、詳細は `framework/testfw/docs/how-to-mock.md` の「呼び出し口のガードと破棄の待ち」を参照してください。  
呼び出し元の情報を渡す確保の関数 (`mock_cplat_<関数>_caller`) は `MOCK_WEAK_IMPL` を使わない通常の関数であり、詳細は `app/cplat/docs/mock-cplat-guideline.md` を参照してください。

`app/cplat/test/libsrc` を作り直した後、`exportTest`、`mockCplatTest`、変更した関数を使う局所テストで確認してください。  
関数ごとの委譲と差し替えは `mockCplatTest` が表から確かめるため、関数ごとのテストは追加しないでください。
