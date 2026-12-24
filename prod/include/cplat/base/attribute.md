# attribute - 属性のマクロ

`attribute.h` は、関数や変数の宣言、文に付ける属性を、処理系によらず同じ書き方で使えるマクロとして提供します。  
利用側は、処理系の拡張 (`__attribute__`、`__declspec`、SAL) を直接書きません。

## ヘッダーの分担

Table: cplat/base のヘッダーの分担

| ヘッダー | 受け持つもの | マクロ |
| --- | --- | --- |
| `compiler.h` | 処理系の判定 | `COMPILER_GCC`、`COMPILER_MSVC`、`COMPILER_UNKNOWN`、`COMPILER_NAME`、`COMPILER_VERSION` |
| `attribute.h` | 関数や変数の宣言、文に付ける属性 | `CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`、`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`、`CPLAT_FALLTHROUGH`、`CPLAT_FORCE_INLINE`、`CPLAT_NO_INLINE`、`CPLAT_NO_RETURN`、`CPLAT_THREAD_LOCAL` |
| `macro.h` | 式やトークンを作るマクロ | `CPLAT_COUNTOF`、`CPLAT_STRINGIFY`、`CPLAT_CONCAT`、`CPLAT_SIZEOF_MEMBER` |

- `attribute.h` は、判定マクロを使うため `compiler.h` を取り込みます。MSVC の場合は、SAL の注釈のために `<sal.h>` も取り込みます。
- `compiler.h` は、`attribute.h` と `macro.h` を取り込みません。判定だけが必要なファイルに、属性や便利マクロの定義を持ち込まないためです。
- 属性のマクロを使うファイルは、`attribute.h` を直接取り込みます。公開ヘッダーが属性のマクロを宣言に使う場合は、その公開ヘッダーが `attribute.h` を取り込みます。

## 処理系ごとの展開

`attribute.h` は、GCC と Clang を同じ属性の構文に展開します。Clang の判定には `__clang__` を使います。`compiler.h` は Clang を `COMPILER_UNKNOWN` に分類するためです。

## 書式の検査

printf 形式と scanf 形式の書式を受け取る関数に、書式と引数の不一致を検査させます。

Table: 書式の検査のマクロ

| マクロ | 置く位置 | GCC と Clang | MSVC | そのほか |
| --- | --- | --- | --- | --- |
| `CPLAT_PRINTF_FORMAT(format_index, first_arg_index)` | 関数の宣言の末尾 (`;` の前) | `__attribute__((format(printf, format_index, first_arg_index)))` | 空 | 空 |
| `CPLAT_SCANF_FORMAT(format_index, first_arg_index)` | 同上 | `__attribute__((format(scanf, format_index, first_arg_index)))` | 空 | 空 |
| `CPLAT_PRINTF_FORMAT_STRING` | 書式の引数の型の前 | 空 | `_Printf_format_string_` | 空 |
| `CPLAT_SCANF_FORMAT_STRING` | 同上 | 空 | `_Scanf_format_string_` | 空 |

- `format_index` と `first_arg_index` は、1 始まりの引数の位置です。`va_list` を受け取る関数は、`first_arg_index` に `0` を指定します。
- MSVC の SAL の注釈は、コード分析 (`/analyze`) を有効にしたビルドでだけ検査されます。`/analyze` を使わないビルドでは、書式の意図を宣言に残す役割になり、警告は増えません。
- 書式の注釈 (`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`) は、宣言と定義の両方の書式の引数に付けます。MSVC の `/analyze` は、宣言と定義で注釈がそろわないと C28251 (宣言と定義で注釈が一致しない) を出します。
- 書式の検査の属性 (`CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`) は、宣言だけに付けます。定義には付けません。
- 宣言に注釈がある関数を mock や stub のライブラリが定義する場合 (`MOCK_WEAK_IMPL(...)` の引数の並びや、stub の関数の定義) も、その定義に同じ注釈を付けます。
- mock のクラスのメソッドの宣言 (`MOCK_METHOD` など) と、`delegate_real_*` のような委譲の関数には、属性も注釈も付けません。
- 書式の検査の属性を使う app は、Doxygen の設定の断片 `app/cplat/prod/Doxyfile.cplat` を、`prod/Doxyfile.part.public` と `prod/Doxyfile.part.internal` (分けない場合は `prod/Doxyfile.part`) の末尾で `@INCLUDE = ../../cplat/prod/Doxyfile.cplat` として取り込みます。断片は、4 つのマクロを Doxygen に空として読ませます。取り込まないと、Doxygen は宣言の末尾の属性を引数の並びの一部として読み、宣言と定義を別の関数として扱います。

## fallthrough

`CPLAT_FALLTHROUGH;` を、`switch` の中で次の `case` へ意図して続ける位置に、文として書きます。コメントだけで示しません。

Table: CPLAT_FALLTHROUGH の展開 (上から順に判定)

| 条件 | 展開 |
| --- | --- |
| C++ (`__cplusplus`) | `[[fallthrough]]` |
| C23 以降 (`__STDC_VERSION__ >= 202311L`) | `[[fallthrough]]` |
| GCC と Clang の C | `__attribute__((fallthrough))` |
| そのほか (MSVC の C など) | 空 (`;` だけが残り、空の文になる) |

> [!NOTE]
> C23 の分岐は、将来の標準への備えです。この環境のコンパイラ (GCC 8.5) ではコンパイルできないため、正しさを確かめられません。

## インライン制御、戻らない関数、スレッド ローカル記憶域

Table: 属性のマクロの展開

| マクロ | GCC | MSVC | そのほか |
| --- | --- | --- | --- |
| `CPLAT_FORCE_INLINE` | `inline __attribute__((always_inline))` | `__forceinline` | `inline` |
| `CPLAT_NO_INLINE` | `__attribute__((noinline))` | `__declspec(noinline)` | 空 |
| `CPLAT_NO_RETURN` | `__attribute__((noreturn))` | `__declspec(noreturn)` | 空 |
| `CPLAT_THREAD_LOCAL` | C は `_Thread_local`、C++ は `thread_local` | `__declspec(thread)` | 空 |

- `CPLAT_FORCE_INLINE` は強制命令ではなく、コンパイラへの強いヒントです。最終的にどう最適化されるかは、コンパイラやビルド オプションにも依存します。
- `CPLAT_NO_RETURN` は、プロセスを終了させるなど、呼び出し元へ戻らない関数の宣言に付けます。コンパイラは呼び出し後の到達不能な経路を把握でき、未初期化変数などの誤検出を減らせます。C17 の `_Noreturn` は C++ から参照するヘッダーで使えないため、コンパイラごとの属性で表します。
- `CPLAT_THREAD_LOCAL` は、ソース ファイル内のファイル スコープ `static` に限って使います。

## 使い方

```c
#include <cplat/base/attribute.h>
#include <cplat/crt/stdio.h>

CPLAT_FORCE_INLINE int fast_add(int a, int b)
{
    return a + b;
}

CPLAT_NO_INLINE void debug_dump(const char *msg)
{
    cplat_fprintf(stderr, "%s\n", msg);
}

/* 書式を受け取る関数: 宣言と定義の引数の型の前に注釈、宣言の末尾だけに属性を付ける。 */
int sample_log(CPLAT_PRINTF_FORMAT_STRING const char *format, ...) CPLAT_PRINTF_FORMAT(1, 2);

int sample_log(CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
    (void)format;
    return 0;
}

int sample_classify(int value)
{
    int score = 0;

    switch (value)
    {
    case 0:
        score += 1;
        CPLAT_FALLTHROUGH;
    case 1:
        score += 1;
        break;
    default:
        break;
    }

    return score;
}
```

## 関連ヘッダー

- `compiler.h`: 処理系の判定
- `macro.h`: 式やトークンを作る便利マクロ
