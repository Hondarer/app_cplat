/**
 *******************************************************************************
 *  @file           attribute.h
 *  @brief          関数や変数の宣言、文に付ける属性を抽象化するマクロを提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/17
 *
 *  処理系ごとに異なる属性の構文 (`__attribute__`、`__declspec`、SAL、`[[...]]`) を、
 *  統一的なマクロで提供します。\n
 *  利用側は、処理系の拡張を直接書かず、このヘッダーのマクロを使います。\n
 *  処理系の判定には、`compiler.h` の判定マクロと `__clang__` を使います。
 *  GCC と Clang は、同じ属性の構文に展開します。\n
 *  MSVC の場合は、SAL の注釈のために `<sal.h>` を取り込みます。
 *
 *  @section        format_check 書式の検査マクロ
 *
 *  printf 形式と scanf 形式の書式を受け取る関数に付けます。\n
 *  書式の検査の属性 (`CPLAT_PRINTF_FORMAT`、`CPLAT_SCANF_FORMAT`) は、宣言だけに付けます。\n
 *  書式の引数の型の前の注釈 (`CPLAT_PRINTF_FORMAT_STRING`、`CPLAT_SCANF_FORMAT_STRING`) は、宣言と定義の両方に付けます。\n
 *  `va_list` を受け取る関数は、`first_arg_index` に `0` を指定します。
 *
 *  Table: 書式の検査マクロ
 *
 *  | マクロ名                                             | 置く位置                 | GCC と Clang                                                        | MSVC                    | その他 |
 *  | ---------------------------------------------------- | ------------------------ | ------------------------------------------------------------------- | ----------------------- | ------ |
 *  | `CPLAT_PRINTF_FORMAT(format_index, first_arg_index)` | 関数の宣言の末尾         | `__attribute__((format(printf, format_index, first_arg_index)))`    | (空)                    | (空)   |
 *  | `CPLAT_SCANF_FORMAT(format_index, first_arg_index)`  | 関数の宣言の末尾         | `__attribute__((format(scanf, format_index, first_arg_index)))`     | (空)                    | (空)   |
 *  | `CPLAT_PRINTF_FORMAT_STRING`                         | 書式の引数の型の前       | (空)                                                                | `_Printf_format_string_` | (空)   |
 *  | `CPLAT_SCANF_FORMAT_STRING`                          | 書式の引数の型の前       | (空)                                                                | `_Scanf_format_string_`  | (空)   |
 *
 *  MSVC の SAL の注釈は、コード分析 (`/analyze`) を有効にしたビルドでだけ検査されます。\n
 *  `/analyze` を使わないビルドでは、書式の意図を宣言に残す役割になります。\n
 *  `/analyze` は、宣言と定義で注釈がそろわないと C28251 を出します。
 *
 *  @section        fallthrough fallthrough マクロ
 *
 *  `CPLAT_FALLTHROUGH;` を、`switch` の中で次の `case` へ意図して続ける位置に、文として書きます。
 *
 *  Table: CPLAT_FALLTHROUGH の展開 (上から順に判定)
 *
 *  | 条件                                     | 展開                          |
 *  | ---------------------------------------- | ----------------------------- |
 *  | C++ (`__cplusplus`)                      | `[[fallthrough]]`             |
 *  | C23 以降 (`__STDC_VERSION__ >= 202311L`) | `[[fallthrough]]`             |
 *  | GCC と Clang の C                        | `__attribute__((fallthrough))` |
 *  | そのほか (MSVC の C など)                | (空。`;` だけが残る)          |
 *
 *  @section        inline_control インライン制御マクロ
 *
 *  コンパイラごとに異なるインライン強制・抑制の構文を、統一的なマクロで提供します。
 *
 *  Table: コンパイラ別のインライン制御マクロ
 *
 *  | マクロ名            | GCC                                   | MSVC                 | その他 |
 *  | ------------------- | ------------------------------------- | -------------------- | ------ |
 *  | CPLAT_FORCE_INLINE  | inline __attribute__((always_inline)) | __forceinline        | inline |
 *  | CPLAT_NO_INLINE     | __attribute__((noinline))             | __declspec(noinline) | (空)   |
 *
 *  @section        no_return 戻らない関数のマクロ
 *
 *  Table: コンパイラ別の戻らない関数のマクロ
 *
 *  | マクロ名         | GCC                       | MSVC                 | その他 |
 *  | ---------------- | ------------------------- | -------------------- | ------ |
 *  | CPLAT_NO_RETURN  | `__attribute__((noreturn))` | `__declspec(noreturn)` | (空)   |
 *
 *  @section        thread_local_storage スレッド ローカル記憶域マクロ
 *
 *  Table: コンパイラ別のスレッド ローカル記憶域マクロ
 *
 *  | マクロ名             | GCC の C        | GCC の C++     | MSVC                 | その他 |
 *  | -------------------- | --------------- | -------------- | -------------------- | ------ |
 *  | CPLAT_THREAD_LOCAL   | `_Thread_local` | `thread_local` | `__declspec(thread)` | (空)   |
 *
 *  @section        attribute_usage 使用例
    @code{.c}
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

#ifndef CPLAT_BASE_ATTRIBUTE_H
#define CPLAT_BASE_ATTRIBUTE_H

#include <cplat/base/compiler.h>

#if defined(COMPILER_MSVC)
    /* 書式の引数の SAL の注釈 (_Printf_format_string_ など) の宣言を取り込む。 */
    #include <sal.h>
#endif /* COMPILER_MSVC */

/**
 *  @ingroup        CPLAT_BASE
 *  @{
 */

#ifdef DOXYGEN
    /**
     *  @brief          printf 形式の書式を受け取る関数の宣言に付け、書式と引数の不一致を検査させます。
     *
     *  関数の宣言の末尾 (`;` の前) に置きます。GCC と Clang では、`__attribute__((format(printf, ...)))` に展開されます。\n
     *  MSVC とそのほかの処理系では、空に展開されます。\n
     *  `va_list` を受け取る関数は、`first_arg_index` に `0` を指定します。
     *
     *  @param[in]      format_index    書式の引数の位置 (1 始まり)。
     *  @param[in]      first_arg_index 書式に対応する最初の可変引数の位置 (1 始まり)。`va_list` の場合は `0`。
     */
    #define CPLAT_PRINTF_FORMAT(format_index, first_arg_index)

    /**
     *  @brief          scanf 形式の書式を受け取る関数の宣言に付け、書式と引数の不一致を検査させます。
     *
     *  関数の宣言の末尾 (`;` の前) に置きます。GCC と Clang では、`__attribute__((format(scanf, ...)))` に展開されます。\n
     *  MSVC とそのほかの処理系では、空に展開されます。\n
     *  `va_list` を受け取る関数は、`first_arg_index` に `0` を指定します。
     *
     *  @param[in]      format_index    書式の引数の位置 (1 始まり)。
     *  @param[in]      first_arg_index 書式に対応する最初の可変引数の位置 (1 始まり)。`va_list` の場合は `0`。
     */
    #define CPLAT_SCANF_FORMAT(format_index, first_arg_index)

    /** printf 形式の書式の引数の型の前に置く注釈です。MSVC では SAL の `_Printf_format_string_` に展開されます。 */
    #define CPLAT_PRINTF_FORMAT_STRING
    /** scanf 形式の書式の引数の型の前に置く注釈です。MSVC では SAL の `_Scanf_format_string_` に展開されます。 */
    #define CPLAT_SCANF_FORMAT_STRING
    /** `switch` の意図した fallthrough を示します。`CPLAT_FALLTHROUGH;` と文として書きます。 */
    #define CPLAT_FALLTHROUGH
#else                         /* !DOXYGEN */
    #if defined(COMPILER_GCC) || defined(__clang__)
        #define CPLAT_PRINTF_FORMAT(format_index, first_arg_index) \
            __attribute__((format(printf, format_index, first_arg_index)))
        #define CPLAT_SCANF_FORMAT(format_index, first_arg_index) \
            __attribute__((format(scanf, format_index, first_arg_index)))
        #define CPLAT_PRINTF_FORMAT_STRING
        #define CPLAT_SCANF_FORMAT_STRING
    #elif defined(COMPILER_MSVC)
        #define CPLAT_PRINTF_FORMAT(format_index, first_arg_index)
        #define CPLAT_SCANF_FORMAT(format_index, first_arg_index)
        #define CPLAT_PRINTF_FORMAT_STRING _Printf_format_string_
        #define CPLAT_SCANF_FORMAT_STRING  _Scanf_format_string_
    #else /* !(COMPILER_GCC || __clang__) && !COMPILER_MSVC */
        #define CPLAT_PRINTF_FORMAT(format_index, first_arg_index)
        #define CPLAT_SCANF_FORMAT(format_index, first_arg_index)
        #define CPLAT_PRINTF_FORMAT_STRING
        #define CPLAT_SCANF_FORMAT_STRING
    #endif /* COMPILER_ */

    /*
     * C23 の分岐 (__STDC_VERSION__ >= 202311L) は、将来の標準への備えである。
     * この環境のコンパイラ (GCC 8.5) は C23 でコンパイルできないため、この分岐の正しさは検証できていない。
     * CPLAT_COUNTOF の _Countof の分岐と同じ考え方である。
     * see: https://gcc.gnu.org/onlinedocs/gcc/Statement-Attributes.html (fallthrough 属性)
     * see: https://en.cppreference.com/w/c/language/attributes/fallthrough ([[fallthrough]] は C23 で導入)
     */
    #if defined(__cplusplus)
        #define CPLAT_FALLTHROUGH [[fallthrough]]
    #elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 202311L)
        #define CPLAT_FALLTHROUGH [[fallthrough]]
    #elif defined(COMPILER_GCC) || defined(__clang__)
        #define CPLAT_FALLTHROUGH __attribute__((fallthrough))
    #else /* !__cplusplus && !C23 && !GCC && !Clang */
        #define CPLAT_FALLTHROUGH
    #endif
#endif /* DOXYGEN */

#ifdef DOXYGEN
    /** インライン展開を強制します。コンパイラに応じた属性に展開されます。 */
    #define CPLAT_FORCE_INLINE
    /** インライン展開を抑制します。コンパイラに応じた属性に展開されます。 */
    #define CPLAT_NO_INLINE
    /** 関数が呼び出し元へ戻らないことを示します。コンパイラに応じた属性に展開されます。 */
    #define CPLAT_NO_RETURN
#else                          /* !DOXYGEN */
    #if defined(COMPILER_GCC)
        #define CPLAT_FORCE_INLINE inline __attribute__((always_inline))
        #define CPLAT_NO_INLINE    __attribute__((noinline))
        #define CPLAT_NO_RETURN    __attribute__((noreturn))
    #elif defined(COMPILER_MSVC)
        #define CPLAT_FORCE_INLINE __forceinline
        #define CPLAT_NO_INLINE    __declspec(noinline)
        #define CPLAT_NO_RETURN    __declspec(noreturn)
    #else /* !COMPILER_GCC && !COMPILER_MSVC */
        #define CPLAT_FORCE_INLINE inline
        #define CPLAT_NO_INLINE
        #define CPLAT_NO_RETURN
    #endif /* COMPILER_ */
#endif     /* DOXYGEN */

#ifdef DOXYGEN
    /** スレッドごとに独立した記憶域を定義します。 */
    #define CPLAT_THREAD_LOCAL
#else                          /* !DOXYGEN */
    #if defined(COMPILER_MSVC)
        #define CPLAT_THREAD_LOCAL __declspec(thread)
    #elif defined(COMPILER_GCC)
        #if defined(__cplusplus)
            #define CPLAT_THREAD_LOCAL thread_local
        #else
            #define CPLAT_THREAD_LOCAL _Thread_local
        #endif
    #else /* !COMPILER_MSVC && !COMPILER_GCC */
        #define CPLAT_THREAD_LOCAL
    #endif
#endif /* DOXYGEN */

/** @} */

#endif /* CPLAT_BASE_ATTRIBUTE_H */
