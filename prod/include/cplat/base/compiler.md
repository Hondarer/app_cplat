# compiler - コンパイラ差異の吸収

`compiler.h` は、コンパイラごとの差異を 1 か所に集約するための基盤ヘッダーです。  
呼び出し側が `__GNUC__` や `_MSC_VER` のような処理系依存マクロを各所で直接判定しなくても、共通マクロ経由で安全に分岐できるようにします。

## 目的

クロス コンパイラ対応のコードでは、処理系ごとに次のような差異が生じます。

- どのコンパイラでビルドされているかの判定方法
- インライン展開の強制や抑制に使う構文
- 警告抑制や属性指定を追加したいときの拡張ポイント

こうした差異をアプリケーション コードに散らすと、分岐条件が増え、保守対象も広がります。  
`compiler.h` は、その最初の吸収点として使う想定です。

## 代表マクロ

`compiler.h` では、コンパイラ差異を吸収するマクロと、配列の要素数を求めるマクロを提供します。

### コンパイラ判定

- `COMPILER_GCC`
- `COMPILER_MSVC`
- `COMPILER_UNKNOWN`
- `COMPILER_NAME`
- `COMPILER_VERSION`

コンパイラ固有の処理が必要な場合は、まずこれらを使って分岐します。

### インライン制御

- `FORCE_INLINE`
- `NO_INLINE`

コンパイラごとに異なる属性記法を、呼び出し側からは同じ書き方で利用できます。

### 戻らない関数

- `NO_RETURN`

プロセスを終了させるなど、呼び出し元へ戻らない関数の宣言に付けます。  
コンパイラは呼び出し後の到達不能な経路を把握でき、未初期化変数などの誤検出を減らせます。  
C17 の `_Noreturn` は C++ から参照するヘッダーで使えないため、コンパイラごとの属性で表します。

### 配列の要素数

- `CPLAT_COUNTOF(array)`

配列の要素数を返します。結果の型は `size_t` で、整数定数式です。配列の要素数、`static_assert`、ほかの定数の定義に使えます。  
引数は評価しません。2 次元の配列を渡した場合は、最も外側の要素数 (行の数) を返します。可変長配列は対象外です。

ポインターを渡した場合の動作は、処理系ごとに異なります。

Table: CPLAT_COUNTOF の実装とポインターを渡した場合の動作

| 処理系 | 実装 | ポインターを渡した場合 |
| --- | --- | --- |
| C2y の `_Countof` が使える C (`__STDC_VERSION__` が 202311L より大きい) | `_Countof(array)` | コンパイル エラー |
| GCC と Clang の C | `sizeof(array) / sizeof((array)[0])` に、配列でない場合に幅が負のビット フィールドになる構造体の `sizeof` の 0 倍を足す | コンパイル エラー |
| C++ (GCC、Clang、MSVC) | 配列の参照を受け取る関数テンプレートの戻り値の型の `sizeof` | コンパイル エラー |
| MSVC の C、その他 | `sizeof(array) / sizeof((array)[0])` | 検出しない |

> [!NOTE]
> MSVC の C では、ポインターを渡してもコンパイル エラーになりません。Linux と Windows の両方でビルドするコードは、GCC のビルドで誤りを検出できます。Windows だけでビルドする C のコードは、レビューで確かめます。

要素が 1 [byte] の `char` の配列の容量には、`CPLAT_COUNTOF` ではなく `sizeof(配列)` を使います。  
`CPLAT_COUNTOF_REQUIRE_ARRAY` と `cplat_countof_helper` は実装の補助で、利用側は使いません。

## 設計の考え方

このヘッダーは「判定そのもの」よりも、「判定の書き方を統一すること」を重視しています。

- コンパイラ判定はこのヘッダーに寄せる
- 呼び出し側は共通マクロを見る
- 処理系固有の属性は共通マクロへ包む

Clang はサポート対象外として `COMPILER_UNKNOWN` に分類します。  
新しい分岐を追加する場合も、呼び出し側で直接 `__GNUC__` などを増やすのではなく、まず `compiler.h` に寄せる方が安全です。

また、`FORCE_INLINE` は「強制命令」ではなく、コンパイラへの強いヒントです。  
最終的にどう最適化されるかは、コンパイラやビルド オプションにも依存します。

## 使い方

### コンパイラごとに実装を分ける

```c
#include <cplat/base/compiler.h>

void print_build_compiler(void)
{
#if defined(COMPILER_GCC)
    /* GCC 向け処理 */
#elif defined(COMPILER_MSVC)
    /* MSVC 向け処理 */
#else /* !COMPILER_GCC && !COMPILER_MSVC */
    /* 未対応処理系向けの保守的な処理 */
#endif /* COMPILER_ */
}
```

### インライン制御を共通マクロで書く

```c
#include <cplat/base/compiler.h>

FORCE_INLINE int fast_add(int a, int b)
{
    return a + b;
}

NO_INLINE void debug_dump(const char *msg)
{
    fprintf(stderr, "%s\n", msg);
}
```

### 配列の要素数を求める

```c
#include <cplat/base/compiler.h>

static const int kLimits[] = {10, 20, 30};

/* 定数の定義と static_assert に使える。 */
enum { kLimitCount = CPLAT_COUNTOF(kLimits) };
static_assert(CPLAT_COUNTOF(kLimits) == 3U, "kLimits の要素数が想定と異なる");

size_t sum_limits(void)
{
    size_t sum = 0U;

    for (size_t i = 0U; i < CPLAT_COUNTOF(kLimits); i++)
    {
        sum += (size_t)kLimits[i];
    }

    return sum;
}
```

## 利用の目安

このヘッダーは、次のような場面で先に見ると整理しやすくなります。

- コンパイラ依存の属性を追加したい
- 警告回避や最適化ヒントを処理系ごとに切り替えたい
- ビルド ログや診断にコンパイラ名やバージョンを出したい

逆に、OS や CPU アーキテクチャーの違いを扱いたい場合は `platform.h` を使います。

## 関連ヘッダー

- `platform.h`: OS とアーキテクチャー差異の吸収
