/**
 *******************************************************************************
 *  @file           macro.h
 *  @brief          式やトークンを作る便利マクロを提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/17
 *
 *  配列の要素数、トークンの文字列化と連結、構造体のメンバーの大きさを求めるマクロを提供します。\n
 *  処理系の判定には、`compiler.h` の判定マクロを使います。
 *
 *  @section        countof 配列の要素数マクロ
 *
 *  `CPLAT_COUNTOF(array)` は、配列の要素数を `size_t` の整数定数式で返します。\n
 *  ポインターを渡した場合の動作は、処理系ごとに異なります。
 *
 *  Table: CPLAT_COUNTOF の実装とポインターを渡した場合の動作
 *
 *  | 処理系                       | 実装                                          | ポインターを渡した場合 |
 *  | ---------------------------- | --------------------------------------------- | ---------------------- |
 *  | C2y の `_Countof` が使える C | `_Countof(array)`                             | コンパイル エラー      |
 *  | GCC と Clang の C            | `sizeof(array) / sizeof((array)[0])` と型検査 | コンパイル エラー      |
 *  | C++ (GCC、Clang、MSVC)       | 配列の参照を受け取る関数テンプレート          | コンパイル エラー      |
 *  | MSVC の C、その他            | `sizeof(array) / sizeof((array)[0])`          | 検出しない             |
 *
 *  @section        stringify_concat 文字列化と連結のマクロ
 *
 *  `CPLAT_STRINGIFY(token)` と `CPLAT_CONCAT(left, right)` は、引数のマクロを展開してから、
 *  それぞれ `#` と `##` を適用する 2 段のマクロです。
 *
 *  @section        sizeof_member メンバーの大きさマクロ
 *
 *  `CPLAT_SIZEOF_MEMBER(type, member)` は、構造体のメンバーの大きさを `size_t` の整数定数式で返します。
 *
 *  @section        macro_usage 使用例
    @code{.c}
    #include <cplat/base/macro.h>

    struct sample_record
    {
        char name[32];
        int  value;
    };

    static const char kArch[] = CPLAT_STRINGIFY(TARGET_ARCH);
    static char       kBuffer[CPLAT_SIZEOF_MEMBER(struct sample_record, name)];
    static int        CPLAT_CONCAT(sample_unique_, __LINE__);
    @endcode
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_BASE_MACRO_H
#define CPLAT_BASE_MACRO_H

#include <cplat/base/compiler.h>
#include <stddef.h>

/**
 *  @ingroup        CPLAT_BASE
 *  @{
 */

#ifdef DOXYGEN
    /**
     *  @brief          配列の要素数を返します。
     *
     *  結果の型は `size_t` で、整数定数式です。配列の要素数、`static_assert`、ほかの定数の定義に使えます。\n
     *  引数は評価しません (`sizeof` の被演算子になるだけです)。\n
     *  2 次元の配列を渡した場合は、最も外側の要素数 (行の数) を返します。可変長配列は対象外です。
     *
     *  引数は配列です。ポインターを渡した場合の動作は、処理系ごとに異なります。
     *
     *  Table: ポインターを渡した場合の動作
     *
     *  | 処理系                                                  | ポインターを渡した場合 |
     *  | ------------------------------------------------------- | ---------------------- |
     *  | C2y の `_Countof` が使える C                            | コンパイル エラー      |
     *  | GCC と Clang の C                                       | コンパイル エラー      |
     *  | C++ (GCC、Clang、MSVC)                                  | コンパイル エラー      |
     *  | MSVC の C、その他                                       | 検出しない             |
     *
     *  要素が 1 [byte] の `char` の配列の容量には、このマクロではなく `sizeof(配列)` を使います。
     *
     *  @param[in]      array   要素数を求める配列。
     *  @return         配列の要素数 (`size_t`)。
     *
     *  @par            使用例
     *  @code{.c}
     *  wchar_t buffer[SAMPLE_PATH_WCHAR_COUNT];
     *
     *  // wchar_t の配列を OS の API に渡す。
     *  GetCurrentDirectoryW((DWORD)CPLAT_COUNTOF(buffer), buffer);
     *
     *  // 表の要素数を for の上限に使う。
     *  static const struct sample_entry kTable[] = {{1, "one"}, {2, "two"}};
     *  for (size_t i = 0; i < CPLAT_COUNTOF(kTable); i++)
     *  {
     *      sample_handle(&kTable[i]);
     *  }
     *  @endcode
     */
    #define CPLAT_COUNTOF(array)
#else /* !DOXYGEN */
    /*
     * 補助の宣言と CPLAT_COUNTOF_REQUIRE_ARRAY は実装の詳細であり、利用側は使わない。
     * C++ の関数テンプレートは宣言だけで定義を持たない。テンプレートは C のリンケージを持てないため、
     * 利用側が extern "C" のブロックの中で取り込んでもコンパイルできるよう、extern "C++" で囲む。
     * see: https://gcc.gnu.org/onlinedocs/gcc/Other-Builtins.html (__builtin_types_compatible_p)
     * see: https://www.open-std.org/jtc1/sc22/wg14/www/docs/n3550.pdf (_Countof。C2y の作業文書 N3550)
     * see: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/countof-macro (MSVC の C は同じ割り算で検出しない)
     */
    #if defined(__cplusplus)
extern "C++"
{
    template <typename T, size_t N> char (&cplat_countof_helper(T (&array)[N]))[N];
}
        #define CPLAT_COUNTOF(array) (sizeof(cplat_countof_helper(array)))
    #elif defined(__STDC_VERSION__) && (__STDC_VERSION__ > 202311L)
        #define CPLAT_COUNTOF(array) (_Countof(array))
    #elif defined(COMPILER_GCC) || defined(__clang__)
        /*
         * 配列でない場合は、幅が負のビット フィールドになり、コンパイル エラーになる。
         * 配列の場合の幅を int の全ビットにして、無名の構造体に末尾の詰め物 (-Wpadded の対象) を作らない。
         */
        #define CPLAT_COUNTOF_REQUIRE_ARRAY(array) \
            (sizeof(struct { \
                 int cplat_countof_requires_array \
                     : (__builtin_types_compatible_p(__typeof__(array), __typeof__(&(array)[0])) \
                            ? -1 \
                            : (int)(sizeof(int) * __CHAR_BIT__)); \
             }) * \
             (size_t)0)
        #define CPLAT_COUNTOF(array) ((sizeof(array) / sizeof((array)[0])) + CPLAT_COUNTOF_REQUIRE_ARRAY(array))
    #else /* !__cplusplus && !_Countof && !GCC && !Clang */
        #define CPLAT_COUNTOF(array) (sizeof(array) / sizeof((array)[0]))
    #endif
#endif /* DOXYGEN */

#ifdef DOXYGEN
    /**
     *  @brief          引数のマクロを展開してから、文字列リテラルにします。
     *
     *  `#` を直接使うと引数のマクロが展開されないため、2 段のマクロにしています。\n
     *  例えば、`TARGET_ARCH` が `linux_el8_x64` に定義されている場合、`CPLAT_STRINGIFY(TARGET_ARCH)` は `"linux_el8_x64"` になります。
     *
     *  @param[in]      token   文字列にするトークン。
     */
    #define CPLAT_STRINGIFY(token)

    /**
     *  @brief          引数のマクロを展開してから、2 つのトークンを連結します。
     *
     *  `##` を直接使うと引数のマクロが展開されないため、2 段のマクロにしています。\n
     *  例えば、`CPLAT_CONCAT(prefix_, __LINE__)` は `prefix_42` のようになります。
     *
     *  @param[in]      left    連結する左のトークン。
     *  @param[in]      right   連結する右のトークン。
     */
    #define CPLAT_CONCAT(left, right)

    /**
     *  @brief          構造体のメンバーの大きさを返します。
     *
     *  結果の型は `size_t` で、整数定数式です。`static_assert` と配列の要素数に使えます。\n
     *  `sizeof` の被演算子になるだけで、評価されない文脈で使います。
     *
     *  @param[in]      type    構造体の型。
     *  @param[in]      member  メンバーの名前。
     *  @return         メンバーの大きさ ([byte])。
     */
    #define CPLAT_SIZEOF_MEMBER(type, member)
#else /* !DOXYGEN */
    /* 内側の補助マクロは実装の詳細であり、利用側は使わない。 */
    #define CPLAT_STRINGIFY_IMPL(token)       #token
    #define CPLAT_STRINGIFY(token)            CPLAT_STRINGIFY_IMPL(token)
    #define CPLAT_CONCAT_IMPL(left, right)    left##right
    #define CPLAT_CONCAT(left, right)         CPLAT_CONCAT_IMPL(left, right)
    #define CPLAT_SIZEOF_MEMBER(type, member) (sizeof(((type *)0)->member))
#endif /* DOXYGEN */

/** @} */

#endif /* CPLAT_BASE_MACRO_H */
