# macro - 式やトークンを作る便利マクロ

`macro.h` は、標準の C で書ける、式やトークンを作る便利マクロを提供します。  
処理系の判定には、`compiler.h` の判定マクロを使います。

## ヘッダーの分担

Table: cplat/base のヘッダーの分担

| ヘッダー | 受け持つもの | 説明 |
| --- | --- | --- |
| `compiler.h` | 処理系の判定 | [compiler.md](compiler.md) |
| `attribute.h` | 関数や変数の宣言、文に付ける属性 | [attribute.md](attribute.md) |
| `macro.h` | 式やトークンを作るマクロ | 本書 |

- `macro.h` は、判定マクロを使うため `compiler.h` を取り込みます。
- `compiler.h` は、`attribute.h` と `macro.h` を取り込みません。判定だけが必要なファイルに、便利マクロの定義を持ち込まないためです。
- 便利マクロを使うファイルは、`macro.h` を直接取り込みます。

## マクロの一覧

Table: macro.h のマクロ

| マクロ | 説明 |
| --- | --- |
| `CPLAT_COUNTOF(array)` | 配列の要素数 |
| `CPLAT_STRINGIFY(token)` | 引数のマクロを展開してから、文字列リテラルにする |
| `CPLAT_CONCAT(left, right)` | 引数のマクロを展開してから、2 つのトークンを連結する |
| `CPLAT_SIZEOF_MEMBER(type, member)` | 構造体のメンバーの大きさ |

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

### 文字列化と連結

- `CPLAT_STRINGIFY(token)`
- `CPLAT_CONCAT(left, right)`

`#` と `##` は、引数がマクロの場合に展開する前の名前へ適用されます。2 つのマクロは、引数のマクロを展開してから `#` と `##` を適用する 2 段のマクロです。

- `CPLAT_STRINGIFY(TARGET_ARCH)` は、`TARGET_ARCH` が `linux_el8_x64` に定義されている場合、`"linux_el8_x64"` になります。
- `CPLAT_CONCAT(prefix_, __LINE__)` は、`prefix_42` のようになります。

内側の補助マクロ (`CPLAT_STRINGIFY_IMPL`、`CPLAT_CONCAT_IMPL`) は実装の詳細で、利用側は使いません。

### メンバーの大きさ

- `CPLAT_SIZEOF_MEMBER(type, member)`

構造体のメンバーの大きさを返します。展開は `(sizeof(((type *)0)->member))` です。  
結果は `size_t` の整数定数式で、`static_assert` と配列の要素数に使えます。`sizeof` の被演算子になるだけで、評価されない文脈で使います。

## 使い方

```c
#include <cplat/base/macro.h>

struct sample_record
{
    char name[32];
    int  value;
};

static const int kLimits[] = {10, 20, 30};

/* 定数の定義と static_assert に使える。 */
enum { kLimitCount = CPLAT_COUNTOF(kLimits) };
static_assert(CPLAT_COUNTOF(kLimits) == 3U, "kLimits の要素数が想定と異なる");

static const char kArch[] = CPLAT_STRINGIFY(TARGET_ARCH);
static char       kBuffer[CPLAT_SIZEOF_MEMBER(struct sample_record, name)];
static int        CPLAT_CONCAT(sample_unique_, __LINE__);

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

## 関連ヘッダー

- `compiler.h`: 処理系の判定
- `attribute.h`: 属性のマクロ
