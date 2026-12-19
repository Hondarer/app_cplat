<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-19 09:19:10 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261216-cplat-utility-macros-overview.md`、`261216-cplat-utility-macros-discussion.md`、`261216-cplat-utility-macros-lightadr.md` (削除あり)
下流文書: `261216-cplat-utility-macros-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。全体管理文書の作業 WBS から再開します。
-->

# 261216 cplat 便利マクロ 最終仕様

## 目的と範囲

### 目的

コンパイラや OS で書き方が変わる属性と、標準の C で書ける便利マクロを、cplat の公開マクロにまとめます。利用側は処理系の拡張 (`__attribute__`、`__declspec`、SAL) を直接書かず、cplat のマクロを使います。

### 適用範囲

- cplat の公開ヘッダー `cplat/base/` の 3 つのヘッダー (`attribute.h`、`compiler.h`、`macro.h`) と、その説明の文書。
- cplat と、cplat に依存する app (porter、override-sample、struct-meta、string-catalog-sample、process-orchestration-sample ほか) の、該当する箇所の移行。
- framework/testfw の書式のマクロの改名。
- cplat の規範、共通の規範、cplat の文書。

### 対象外

次のマクロは置きません。

Table: 置かないマクロと理由

| 候補 | 理由 |
| --- | --- |
| 戻り値の無視の警告 (`warn_unused_result`、`[[nodiscard]]`) | 規範は失敗を伝える先がない呼び出しを `(void)` で破棄することを認めており、GCC の C の `warn_unused_result` は `(void)` で抑止できない。`(void)` による破棄を許容し、検査しない |
| 整数のオーバーフローの検査 | 規範の現状 (手書きの事前検査) のまま |
| `container_of` | `const` を外すキャストと、型の検査がない |
| MIN と MAX | 引数を 2 回評価し、三項演算子を使う。型の混在で警告が出る |
| 切り上げと整列 | オーバーフローの検査が要り、検査付きの関数のほうが安全 |
| ビットの定数 | 幅と符号を型で決める必要がある。規範はビット フラグを整数定数で書く |
| 未使用の印、廃止の印、`likely`、`restrict`、`packed`、`alignof`、`static_assert`、関数名、デバッグ ブレーク、到達しない箇所、ビット演算、バイト オーダー、ゼロ クリア、型の幅の検査、警告の抑止 | 標準の書き方か既存の関数や規範で足りる、または使用がない |

可視性 (`CPLAT_EXPORT`)、ライブラリの読み込み時の処理 (`shared_lib_lifecycle.h`)、testfw の `weak` は、専用の仕組みがあるため対象にしません。

## ヘッダーの構成

Table: cplat/base のヘッダーの分担

| ヘッダー | 受け持つもの | マクロ |
| --- | --- | --- |
| `cplat/base/compiler.h` | 処理系の判定 | `COMPILER_GCC`、`COMPILER_MSVC`、`COMPILER_UNKNOWN`、`COMPILER_NAME`、`COMPILER_VERSION` |
| `cplat/base/attribute.h` (新設) | 関数や変数の宣言、文に付ける属性 | `CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`、`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`、`CPLAT_FALLTHROUGH`、`CPLAT_FORCE_INLINE`、`CPLAT_NO_INLINE`、`CPLAT_NO_RETURN`、`CPLAT_THREAD_LOCAL` |
| `cplat/base/macro.h` (新設) | 式やトークンを作るマクロ | `CPLAT_COUNTOF`、`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER` |

- `attribute.h` と `macro.h` は、判定マクロを使うため `compiler.h` を取り込みます。
- `compiler.h` は、`attribute.h` と `macro.h` を取り込みません。マクロを使うファイルは、必要なヘッダーを直接取り込みます。公開ヘッダーが属性のマクロを宣言に使う場合は、その公開ヘッダーが `attribute.h` を取り込みます。
- 旧名の互換定義は残しません。`compiler.h` から移すマクロと改名するマクロの利用箇所は、同じ変更ですべて改めます。

## マクロの仕様

### 処理系の分岐

GCC と Clang は、同じ属性の構文に展開します。Clang の判定には `__clang__` を使います (`compiler.h` は Clang を `COMPILER_UNKNOWN` に分類するため)。

```c
#if defined(COMPILER_GCC) || defined(__clang__)
    /* GCC と Clang の属性 */
#elif defined(COMPILER_MSVC)
    /* MSVC の属性または SAL */
#else
    /* 空に展開する */
#endif
```

### 書式の検査

Table: 書式の検査のマクロ

| マクロ | 置く位置 | GCC と Clang | MSVC | そのほか |
| --- | --- | --- | --- | --- |
| `CPLAT_PRINTF_FORMAT(format_index, first_arg_index)` | 関数の宣言の末尾 (`;` の前) | `__attribute__((format(printf, format_index, first_arg_index)))` | 空 | 空 |
| `CPLAT_SCANF_FORMAT(format_index, first_arg_index)` | 同上 | `__attribute__((format(scanf, format_index, first_arg_index)))` | 空 | 空 |
| `CPLAT_PRINTF_FORMAT_STRING` | 書式の引数の型の前 | 空 | `_Printf_format_string_` | 空 |
| `CPLAT_SCANF_FORMAT_STRING` | 同上 | 空 | `_Scanf_format_string_` | 空 |

- `va_list` を受け取る関数は、`first_arg_index` に `0` を指定します。
- MSVC の SAL の注釈は、コード分析 (`/analyze`) を有効にしたビルドでだけ検査されます。現在のビルドは `/analyze` を使わないため、注釈は書式の意図を宣言に残す役割になります。`attribute.h` は、MSVC の場合に `<sal.h>` を取り込みます。
- 書式の引数の注釈 (`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`) は、宣言と定義の両方に付けます。宣言に注釈がある関数を mock や stub のライブラリが定義する場合も、その定義に同じ注釈を付けます。MSVC の `/analyze` は、宣言と定義で注釈が一致しない場合に C28251 を出します。
- 書式の検査の属性 (`CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`) は、宣言だけに付けます。
- mock のクラスのメソッドの宣言 (`mock_cplat` の `MOCK_METHOD` など) には、属性も注釈も付けません。

```c
#include <cplat/base/attribute.h>

CPLAT_EXPORT int CPLAT_API cplat_snprintf(char *dest, size_t dest_size, CPLAT_PRINTF_FORMAT_STRING const char *format,
                                          ...) CPLAT_PRINTF_FORMAT(3, 4);

/* 定義 (stdio.c) */
int cplat_snprintf(char *dest, const size_t dest_size, CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
```

### fallthrough

`CPLAT_FALLTHROUGH;` を、`switch` の中で次の `case` へ意図して続ける位置に、文として書きます。

Table: CPLAT_FALLTHROUGH の展開

| 条件 (上から順に判定) | 展開 |
| --- | --- |
| C++ (`__cplusplus`) | `[[fallthrough]]` |
| C23 以降 (`__STDC_VERSION__ >= 202311L`) | `[[fallthrough]]` |
| GCC と Clang の C | `__attribute__((fallthrough))` |
| そのほか (MSVC の C など) | 空 (`;` だけが残り、空の文になる) |

> [!NOTE]
> C23 の分岐は、この環境のコンパイラ (GCC 8.5) ではコンパイルできず、正しさを確かめられません。将来の標準への分岐を先に用意するもので、`CPLAT_COUNTOF` の `_Countof` の分岐と同じ考え方です。

### 既存の属性のマクロの改名

Table: 改名して attribute.h へ移すマクロ

| 旧名 (compiler.h) | 新名 (attribute.h) | 展開 |
| --- | --- | --- |
| `FORCE_INLINE` | `CPLAT_FORCE_INLINE` | 変更なし |
| `NO_INLINE` | `CPLAT_NO_INLINE` | 変更なし |
| `NO_RETURN` | `CPLAT_NO_RETURN` | 変更なし |
| `THREAD_LOCAL` | `CPLAT_THREAD_LOCAL` | 変更なし |

改名するだけのマクロには、C23 の分岐を加えません。

### 標準の C の便利マクロ

Table: macro.h のマクロ

| マクロ | 展開 | 説明 |
| --- | --- | --- |
| `CPLAT_COUNTOF(array)` | 現在の `compiler.h` の定義のまま | 配列の要素数。仕様は変えずに移す |
| `CPLAT_STRINGIFY(token)` | 引数のマクロを展開してから `#` で文字列にする 2 段のマクロ | 例: `CPLAT_STRINGIFY(TARGET_ARCH)` が `"linux_el8_x64"` になる |
| `CPLAT_CONCAT(left, right)` | 引数のマクロを展開してから `##` で連結する 2 段のマクロ | 例: `CPLAT_CONCAT(prefix_, __LINE__)` |
| `CPLAT_SIZEOF_MEMBER(type, member)` | `(sizeof(((type *)0)->member))` | 構造体のメンバーの大きさ。評価されない文脈で使う |

- 2 段のマクロの内側の補助マクロ (`CPLAT_STRINGIFY_IMPL`、`CPLAT_CONCAT_IMPL`) は実装の詳細で、利用側は使いません。
- `CPLAT_SIZEOF_MEMBER` の結果は `size_t` の整数定数式で、`static_assert` と配列の要素数に使えます。

## 移行

### 処理系の属性の直書き

Table: 置き換える直書き

| 場所 | 現状 | 件数 | 置き換え |
| --- | --- | --- | --- |
| cplat の公開ヘッダー (`crt/fcntl.h`、`crt/stdio.h`、`crt/string.h`、`crt/sys/stat.h`、`crt/unistd.h`、`prompt/pinned_prompt.h`、`prompt/prompt.h`) | `#if defined(COMPILER_GCC)` で囲んだ `__attribute__((format(...)))` | 21 か所 | `CPLAT_PRINTF_FORMAT` または `CPLAT_SCANF_FORMAT`。書式の引数に `CPLAT_PRINTF_FORMAT_STRING` または `CPLAT_SCANF_FORMAT_STRING` |
| cplat のテスト `stackLimitTest.cc` | `__attribute__((noinline))` | 1 か所 | `CPLAT_NO_INLINE`。同じファイルの `[[noreturn]]` は C++ の標準の書き方のため、そのまま |
| porter の製品コード `api/api_open_paths.c` | `/* fall through */` | 2 か所 | `CPLAT_FALLTHROUGH;` |

### 属性を新しく付ける関数

Table: 属性を新しく付ける関数

| 場所 | 関数 |
| --- | --- |
| cplat の公開ヘッダー `cplat/trace/tracer.h` | `cplat_tracer_writef_at`、`cplat_tracer_vwritef_at`、`cplat_tracer_write_hexf_at`、`cplat_tracer_vwrite_hexf_at` |
| cplat の内部ヘッダー `cplat/crt/path_format.h` | `cplat_internal_vformat_path` |
| porter の内部ヘッダー `porter/infra/potr_trace.h` | `potr_internal_trace_socket_failure_at` |
| override-sample の公開ヘッダー `base/base_spec.h` | `base_console_output` |
| struct-meta の内部ヘッダー `struct_meta/parse/diagnostic.h` | `struct_meta_internal_diagnose` |

書式の検査の属性と SAL の注釈を付けます。新しく出る警告は、同じ変更ですべて解消します (書式または引数を直します)。測った件数と内訳は「[新しく出る警告](#新しく出る警告)」に示します。

### 書式の注釈を付ける定義

宣言の書式の引数に `CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`、`TESTFW_PRINTF_FORMAT_STRING` がある関数は、すべての定義に同じ注釈を付けます。

Table: 書式の注釈を付ける定義

| 場所 | 定義 |
| --- | --- |
| cplat の製品コード | `prod/libsrc/cplat/` の書式の関数の定義 (`crt/stdio.c`、`crt/string.c`、`crt/*_format.c`、`prompt/`、`trace/` など) |
| cplat のテストのライブラリ | `mock_cplat` と `stub_cplat` が定義する同じ関数 |
| framework/testfw | `TESTFW_PRINTF_FORMAT_STRING` を宣言に付けた関数の定義 (`allocprintf.cc`、`mock_libc` の `mock_printf.cc`、`mock_fprintf.cc`、`mock_vfprintf.cc` など) |
| porter、struct-meta、override-sample | `potr_internal_trace_socket_failure_at`、`struct_meta_internal_diagnose`、`base_console_output` の定義 |

### Doxygen の記述

- `attribute.h` と `macro.h` の Doxygen 用の `#define` の説明は、`#define` の前の行に書きます。行末の `/**< */` は、マクロを展開する説明の欠落の検査で、展開した先の引数へ入ります。
- `attribute.h`、`macro.h`、`compiler.h` の節のラベルは、ヘッダーごとに異なる名前にします。
- Doxygen が宣言の末尾の `CPLAT_PRINTF_FORMAT(...)` と `CPLAT_SCANF_FORMAT(...)` を空として読むように、cplat に Doxygen の設定の断片 `app/cplat/prod/Doxyfile.cplat-attributes` を置きます。属性を空として読まないと、Doxygen は属性を引数の並びの一部として読み、宣言と定義を別の関数として扱います。
- cplat の属性を使う app (cplat、porter、struct-meta、override-sample) の `prod/Doxyfile.part.public` と `prod/Doxyfile.part.internal` は、断片を `@INCLUDE = ../../cplat/prod/Doxyfile.cplat-attributes` で取り込みます。doxyfw は `app/<name>/prod` で Doxygen を実行するため、相対パスはそこを起点に解決されます。

```text
# app/cplat/prod/Doxyfile.cplat-attributes
MACRO_EXPANSION        = YES
EXPAND_ONLY_PREDEF     = YES
PREDEFINED            += "CPLAT_PRINTF_FORMAT(format_index, first_arg_index)=" \
                         "CPLAT_SCANF_FORMAT(format_index, first_arg_index)=" \
                         CPLAT_PRINTF_FORMAT_STRING= CPLAT_SCANF_FORMAT_STRING=
```

### 新しく出る警告

属性を付けた場合の新しい警告を、Linux の GCC で測りました。6 関数 (`cplat_tracer_vwritef_at` と `cplat_internal_vformat_path` を除く) は、ビルドの警告のフラグ (`-Wall -Wextra -Wformat=2` ほか) で、cplat、porter、override-sample、service-sample、struct-meta の製品とテストの 479 の翻訳単位 (C 349、C++ 130) を、属性のない状態と属性を付けた状態で比べました。マクロを経由する呼び出しを含め、呼び出しは約 570 か所です。`cplat_tracer_vwritef_at` と `cplat_internal_vformat_path` は、宣言と呼び出しを含む cplat の 6 つのソース (`tracer.c`、`path_format.c` と、パスの書式を受け取る crt の 4 つのソース) と、C++ からの呼び出しの形を再現した確認用のソースで測りました。

| 関数 | 属性 | 新しい警告 |
| --- | --- | --- |
| `cplat_tracer_writef_at` | `(4, 5)` | 0 |
| `cplat_tracer_vwritef_at` | `(4, 0)` | 0 |
| `cplat_tracer_write_hexf_at` | `(6, 7)` | 0 |
| `cplat_tracer_vwrite_hexf_at` | `(6, 0)` | 0 |
| `potr_internal_trace_socket_failure_at` | `(5, 6)` | 0 |
| `base_console_output` | `(1, 2)` | 0 |
| `struct_meta_internal_diagnose` | `(3, 4)` | 0 |
| `cplat_internal_vformat_path` | `(3, 0)` | 0 |

> [!NOTE]
> Windows 専用のソース (`service_windows.c` など 5 件) と、クロスプラットフォームのソースの Windows 専用の部分は、Linux の GCC ではコンパイルされないため測っていません。`service_windows.c` の 21 か所の呼び出しは目視で確かめ、書式と引数の不一致はありませんでした。MSVC の `_Printf_format_string_` は、コード分析 (`/analyze`) を有効にしたときだけ検査するため、通常のビルドの警告は増えません。

### 改名するマクロと移すマクロの利用箇所

- `FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL` の利用箇所 (cplat の `abort.h`、`error.c`、`abort.c`、`memory_lock.c`、`regexCoverageTest.cc`) を新しい名前に改め、`attribute.h` を取り込みます。
- `CPLAT_COUNTOF` を使うファイル (cplat 54、porter 11、string-catalog-sample 4、override-sample 2、struct-meta 2。公開ヘッダーの `shared_lib_lifecycle.h` を含む) に、`macro.h` の取り込みを加えます。`CPLAT_COUNTOF` のためだけに `compiler.h` を取り込んでいるファイルは、`compiler.h` の取り込みを `macro.h` に置き換えます。

### 標準の C の便利マクロへの置き換え

Table: 置き換える既存の処理

| 場所 | 現状 | 置き換え |
| --- | --- | --- |
| override-sample のテスト `overrideSampleIntegrationTest.cc` | `TOSTRING` と `_STRINGIFY` (予約識別子) の定義と使用 | 定義を削除し、`CPLAT_STRINGIFY` を使う |
| porter の製品コード (`protocol/packet.c`、`protocol/packet_seal.c`、`thread/potr_send_thread.c`) | `sizeof(((type *)0)->member)` | `CPLAT_SIZEOF_MEMBER(type, member)` |
| struct-meta の生成器 (`struct_meta_gen_emit.c`) が出力する式 | `sizeof(((%s *)0)->...)` | `CPLAT_SIZEOF_MEMBER(%s, ...)`。生成コードが `macro.h` を取り込むよう、生成器のひな形も改める |

struct-meta の生成コードは、すでに `cplat_hashtable_attach()` を呼んで `libcplat` に依存しているため、依存の向きは変わりません。testfw の `CAT` は、framework が app を参照しないため、そのままにします。

### testfw の書式のマクロ

Table: testfw の format_attr.h の改名

| 旧名 | 新名 |
| --- | --- |
| `PRINTF_ATTR(fmt_index, first_arg)` | `TESTFW_PRINTF_FORMAT(fmt_index, first_arg)` |
| `SCANF_ATTR(fmt_index, first_arg)` | `TESTFW_SCANF_FORMAT(fmt_index, first_arg)` |
| `PRINTF_FMT` | `TESTFW_PRINTF_FORMAT_STRING` |
| `SCANF_FMT` | `TESTFW_SCANF_FORMAT_STRING` |

予約識別子のインクルード ガード `_FORMAT_ATTR_H` を `FORMAT_ATTR_H` に改めます。利用箇所 (`mock_stdio.h`、`test_com.h`) も同じ変更で改めます。

## 規範と文書

### cplat の規範 (app/cplat/docs/coding-guideline.md)

- 「汎用ヘルパー マクロの名前」の表から、`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL` を外します。新設する同種のマクロには `CPLAT_` を付けることに改めます。
- 次の使用の義務を加えます。対象は cplat と cplat に依存する app です。
    - printf 形式または scanf 形式の書式を受け取る関数の宣言には、`CPLAT_PRINTF_FORMAT` または `CPLAT_SCANF_FORMAT` を付け、書式の引数に `CPLAT_PRINTF_FORMAT_STRING` または `CPLAT_SCANF_FORMAT_STRING` を付けます。
    - `switch` の意図した fallthrough には `CPLAT_FALLTHROUGH;` を書きます。コメントだけで示しません。
    - 処理系の属性 (`__attribute__((format(...)))`、`__attribute__((fallthrough))`、`__attribute__((noinline))` など) を直接書きません。
    - 配列の要素数、トークンの文字列化と連結、メンバーの大きさには、`macro.h` のマクロを使います。
- 「検証」に、直書きを探す grep のコマンドを載せます。専用のスクリプトは作りません。

```bash
git grep --recurse-submodules -nE '__attribute__\(\((format|fallthrough|noinline|always_inline|noreturn)' -- app ':!app/cplat/prod/include/cplat/base/attribute.h' ':!app/cjson' ':!app/lua' ':!app/openssl' ':!app/sqlite' ':!app/zlib'
git grep --recurse-submodules -nE '/\* *fall ?through' -- app ':!app/cjson' ':!app/lua' ':!app/openssl' ':!app/sqlite' ':!app/zlib'
```

### 共通の規範 (app/general/docs/coding-guideline.md)

- 処理系の属性と便利マクロについて、cplat を使う app は cplat の規範に従うことを、cplat の規範への参照として加えます。
- 例に挙げている `FORCE_INLINE`、`NO_INLINE`、`THREAD_LOCAL` を新しい名前に改めます。

### cplat の文書

Table: cplat の文書の変更

| 文書 | 変更 |
| --- | --- |
| `prod/include/cplat/base/compiler.md` | 判定マクロの説明だけを残す。マクロを用意しない処理の書き方の対応表を加える |
| `prod/include/cplat/base/attribute.md` (新設) | 属性のマクロの説明と使い方 |
| `prod/include/cplat/base/macro.md` (新設) | `CPLAT_COUNTOF` の節を `compiler.md` から移し、ほかの 3 つのマクロの説明を加える |
| `docs/api-cheatsheet.md` | 「コンパイラ検出およびインライン制御マクロ」の表を、新しい名前とヘッダーに改める。新設のマクロの行を加える |
| `docs/platform-abstraction-guideline.md` | `FORCE_INLINE`、`NO_INLINE`、`NO_RETURN` を新しい名前とヘッダーに改める |

`framework/doxyfw/docs/` の Doxygen の記法の例に出てくる `FORCE_INLINE` は、cplat を参照しない一般の例のため、変えません。

## ABI と互換性への影響

- マクロの改名と移動は、エクスポートするシンボルと構造体の配置を変えません。
- 公開ヘッダーの属性のマクロの名前と取り込むヘッダーが変わるため、利用側のソースは、新しい名前と取り込みに書き換えるまでコンパイルできません。旧名は残しません。
- 書式の属性を新しく付けた関数を呼ぶ利用側には、書式と引数の不一致の警告が出るようになります。

## 受入条件と検証方法

Table: 受入条件

| ID | 条件 | 確認の方法 |
| --- | --- | --- |
| A-1 | 3 つのヘッダーが仕様どおりのマクロを持ち、`compiler.h` が判定マクロだけを持つ | ヘッダーを読んで確かめる |
| A-2 | 旧名 (`FORCE_INLINE`、`NO_INLINE`、`NO_RETURN`、`THREAD_LOCAL`、testfw の 4 つ) が、第一者のコードと正本の文書に残っていない (`docs/prompts/` と生成物、doxyfw の一般の例を除く) | `git grep` |
| A-3 | 処理系の属性の直書きと fallthrough のコメントが、cplat と cplat に依存する app に残っていない | 規範の「検証」の grep の結果が 0 件 |
| A-4 | 各マクロが処理系ごとに仕様どおりに展開する | 使い捨ての確認用のソースで、GCC の C17 と C++17 は WSL で、MSVC の C と C++ は Windows 側のセッションで 1 回確かめて記録する。書式の不一致の警告、fallthrough の警告の抑止、`CPLAT_STRINGIFY` と `CPLAT_CONCAT` の展開、`CPLAT_SIZEOF_MEMBER` の値を含む |
| A-5 | 変更した app のビルドとテストが成功し、内容のある `.warn` が増えない | WSL と Windows で、変更した app の `make` と `make test` |
| A-6 | 属性を新しく付けた関数について、`mock_cplat` とエクスポート テストがコンパイルできる | A-5 に含む |
| A-7 | struct-meta の生成コードが `CPLAT_SIZEOF_MEMBER` を使い、生成物の検証が成功する | struct-meta の `make` と `make test`、CI の `verify-gen` |
| A-8 | 規範と文書が新しい名前と規則を示す | 文書を確かめる。変更した Markdown は `text_style_jp.py --dry-run` が問題を報告しない |
| A-9 | 書式の注釈が宣言と定義でそろい、この案件の変更による Doxygen の警告がない | 注釈を付けた宣言と定義を grep で照合する。cplat、porter、struct-meta、override-sample の `make doxy` の `.warn` と、CI の `docs-warns` に、この案件の変更による警告がない。MSVC の `/analyze` で C28251 が出ないことを、Windows 側のセッションで A-4 の確認用のソースの定義に注釈を付けて確かめる |

## 作業 WBS の案

Table: 作業 WBS の案

| WBS | 作業 | 対象 | 受入条件 |
| --- | --- | --- | --- |
| 4.1 | `attribute.h` と `macro.h` の新設、`compiler.h` からの移動と改名 | `app/cplat/prod/include/cplat/base/` | A-1 |
| 4.2 | cplat の公開ヘッダーの直書きの置き換えと、付け漏れの関数への属性の付与、改名と移動の利用箇所の移行 | cplat | A-2、A-3 |
| 4.3 | cplat に依存する app の移行と、新しく出た警告の解消 | porter、override-sample、struct-meta (生成器を含む)、string-catalog-sample ほか | A-2、A-3、A-7 |
| 4.4 | testfw の書式のマクロの改名 | framework/testfw | A-2 |
| 4.5 | 規範と文書の更新 | cplat の規範と文書、共通の規範 | A-8 |
| 4.6 | 局所テストと、使い捨ての確認用のソースでの展開の確認 (WSL) | 変更した app | A-4、A-5、A-6 |
| 4.7 | Windows での確認 (Windows 側のセッション) | 変更した app、確認用のソース | A-4、A-5 |
| 4.8 | 書式の注釈の定義への付与と、Doxygen の記述の修正。Doxygen の設定の断片の新設と取り込み。変更した app の `make` と `make test` (WSL と Windows)、4 つの app の `make doxy` | 書式の注釈を付ける定義、`attribute.h`、`macro.h`、`compiler.h`、規範、`Doxyfile.cplat-attributes`、4 つの app の `Doxyfile.part.*` | A-5、A-9 |
| 4.9 | 受入条件との照合と、簡易 ADR の最終確認 | 全体 | すべて |
| 4.10 | 残課題一覧の整理 | 案件の残課題一覧 | なし |

- 実装は、char 配列の容量の案件の改名のコミットの後に始めます (コミット済み)。
- cplat のヘッダーを変えるため、cplat の `make` の後に利用側の app を `make` します。cplat のライブラリや mock を変えている間は、利用側をビルドしません。
- 変更する app が多いため、全体のビルドとテストの前に、費用を示して確認を取ります。

## 永続的な知見の反映計画

Table: 永続的な知見の反映先

| 知見 | 反映先 |
| --- | --- |
| 3 つのヘッダーの分担と、`compiler.h` から取り込まない理由 | `compiler.md`、`attribute.md`、`macro.md` |
| 属性と便利マクロの使用の義務と、検証の grep | cplat の規範 |
| MSVC の SAL の注釈は `/analyze` のときだけ検査されること | `attribute.md` |
| 書式の注釈を宣言と定義の両方に付けること (C28251) | cplat の規範、`attribute.md` |
| cplat の属性を使う app は、Doxygen の設定の断片を取り込むこと | cplat の規範、`attribute.md`、断片の先頭のコメント |
| C23 の分岐は将来の標準への備えで、この環境では検証できないこと | `attribute.h` のコメント |
| マクロを用意しない処理の書き方 | `compiler.md` の対応表 |
