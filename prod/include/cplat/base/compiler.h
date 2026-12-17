/**
 *******************************************************************************
 *  @file           compiler.h
 *  @brief          コンパイラを検出し、差異を抽象化するマクロを提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/02/06
 *
 *  コンパイラの種類とバージョンを検出し、統一的なマクロを定義します。\n
 *  また、コンパイラ固有のインライン制御属性とスレッド ローカル記憶域を抽象化し、
 *  配列の要素数を求めるマクロを提供します。
 *
 *  @section        compiler_detection コンパイラ検出マクロ
 *
 *  検出されたコンパイラに応じて、以下のマクロを定義します。
 *
 *  Table: コンパイラの識別マクロとバージョン形式
 *
 *  | コンパイラ | 識別マクロ       | COMPILER_NAME | COMPILER_VERSION の形式             |
 *  | ---------- | ---------------- | ------------- | ----------------------------------- |
 *  | GCC        | COMPILER_GCC     | "GCC"         | major * 10000 + minor * 100 + patch |
 *  | MSVC       | COMPILER_MSVC    | "MSVC"        | _MSC_VER の値 (例: 1943)            |
 *  | その他     | COMPILER_UNKNOWN | "Unknown"     | 0                                   |
 *
 *  @section        inline_control インライン制御マクロ
 *
 *  コンパイラごとに異なるインライン強制・抑制の構文を、統一的なマクロで提供します。
 *
 *  Table: コンパイラ別のインライン制御マクロ
 *
 *  | マクロ名     | GCC                                   | MSVC                  | その他 |
 *  | ------------ | ------------------------------------- | --------------------  | ------ |
 *  | FORCE_INLINE | inline __attribute__((always_inline)) | __forceinline         | inline |
 *  | NO_INLINE    | __attribute__((noinline))             | __declspec(noinline)  | (空)   |
 *
 *  @section        thread_local_storage スレッド ローカル記憶域マクロ
 *
 *  Table: コンパイラ別のスレッド ローカル記憶域マクロ
 *
 *  | マクロ名              | GCC の C        | GCC の C++     | MSVC                 | その他 |
 *  | --------------------- | --------------- | -------------- | -------------------- | ------ |
 *  | THREAD_LOCAL          | `_Thread_local` | `thread_local` | `__declspec(thread)` | (空)   |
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
 *  @section        usage 使用例
    @code{.c}
    #include "compiler.h"
    #include <cplat/crt/stdio.h>

    FORCE_INLINE int fast_add(int a, int b)
    {
        return a + b;
    }

    NO_INLINE void debug_dump(const char *msg)
    {
        cplat_fprintf(stderr, "%s\n", msg);
    }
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

#ifndef COMPILER_H
#define COMPILER_H

#include <stddef.h>

/**
 *  @ingroup        CPLAT_BASE
 *  @{
 */

#ifdef DOXYGEN
    #define COMPILER_GCC            /**< GCC コンパイラの場合に定義されます。 */
    #define COMPILER_MSVC           /**< MSVC コンパイラの場合に定義されます。 */
    #define COMPILER_UNKNOWN        /**< 未知のコンパイラの場合に定義されます。 */
    #define COMPILER_NAME    "name" /**< コンパイラ名の文字列 ("MSVC", "GCC", "Unknown")。 */
    #define COMPILER_VERSION 0      /**< コンパイラ バージョンの数値。 */
#else                               /* !DOXYGEN */
    #if defined(_MSC_VER)
        #define COMPILER_MSVC
        #define COMPILER_NAME    "MSVC"
        #define COMPILER_VERSION _MSC_VER
    /*
     * Clang は GCC 互換のため __GNUC__ を定義する。除外しないと Clang を GCC と誤認する。
     * see: https://clang.llvm.org/docs/UsersManual.html#cmdoption-fgnuc-version
     */
    #elif defined(__GNUC__) && !defined(__clang__)
        #define COMPILER_GCC
        #define COMPILER_NAME                     "GCC"
        /* GCC バージョン番号のマイナー部・パッチ部 1 桁あたり 2 桁分の基数。 */
        #define COMPILER_GCC_VERSION_PART_BASE    100
        /* GCC メジャー バージョン番号の重み。 */
        #define COMPILER_GCC_VERSION_MAJOR_WEIGHT (COMPILER_GCC_VERSION_PART_BASE * COMPILER_GCC_VERSION_PART_BASE)
        #define COMPILER_VERSION \
            (__GNUC__ * COMPILER_GCC_VERSION_MAJOR_WEIGHT + __GNUC_MINOR__ * COMPILER_GCC_VERSION_PART_BASE + \
             __GNUC_PATCHLEVEL__)
    #else
        #define COMPILER_UNKNOWN
        #define COMPILER_NAME    "Unknown"
        #define COMPILER_VERSION 0
    #endif
#endif /* DOXYGEN */

#ifdef DOXYGEN
    #define FORCE_INLINE /**< インライン展開を強制します。コンパイラに応じた属性に展開されます。 */
    #define NO_INLINE    /**< インライン展開を抑制します。コンパイラに応じた属性に展開されます。 */
    #define NO_RETURN    /**< 関数が呼び出し元へ戻らないことを示します。コンパイラに応じた属性に展開されます。 */
#else                    /* !DOXYGEN */
    #if defined(COMPILER_GCC)
        #define FORCE_INLINE inline __attribute__((always_inline))
        #define NO_INLINE    __attribute__((noinline))
        #define NO_RETURN    __attribute__((noreturn))
    #elif defined(COMPILER_MSVC)
        #define FORCE_INLINE __forceinline
        #define NO_INLINE    __declspec(noinline)
        #define NO_RETURN    __declspec(noreturn)
    #else /* !COMPILER_GCC && !COMPILER_MSVC */
        #define FORCE_INLINE inline
        #define NO_INLINE
        #define NO_RETURN
    #endif /* COMPILER_ */
#endif     /* DOXYGEN */

#ifdef DOXYGEN
    #define THREAD_LOCAL /**< スレッドごとに独立した記憶域を定義します。 */
#else                    /* !DOXYGEN */
    #if defined(COMPILER_MSVC)
        #define THREAD_LOCAL __declspec(thread)
    #elif defined(COMPILER_GCC)
        #if defined(__cplusplus)
            #define THREAD_LOCAL thread_local
        #else
            #define THREAD_LOCAL _Thread_local
        #endif
    #else /* !COMPILER_MSVC && !COMPILER_GCC */
        #define THREAD_LOCAL
    #endif
#endif /* DOXYGEN */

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
                     : (__builtin_types_compatible_p(__typeof__(array), __typeof__(&(array)[0])) ? -1 : (int)(sizeof(int) * __CHAR_BIT__)); \
             }) * \
             (size_t)0)
        #define CPLAT_COUNTOF(array) ((sizeof(array) / sizeof((array)[0])) + CPLAT_COUNTOF_REQUIRE_ARRAY(array))
    #else /* !__cplusplus && !_Countof && !GCC && !Clang */
        #define CPLAT_COUNTOF(array) (sizeof(array) / sizeof((array)[0]))
    #endif
#endif /* DOXYGEN */

/** @} */

#endif /* COMPILER_H */
