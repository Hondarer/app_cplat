/**
 *******************************************************************************
 *  @file           compiler.h
 *  @brief          コンパイラを検出し、差異を抽象化するマクロを提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/02/06
 *
 *  コンパイラの種類とバージョンを検出し、統一的なマクロを定義します。\n
 *  属性のマクロは `attribute.h`、式やトークンを作るマクロは `macro.h` が提供します。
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
 *  @section        compiler_usage 使用例
    @code{.c}
    #include <cplat/base/compiler.h>

    #if defined(COMPILER_GCC)
    // GCC 固有の処理
    #elif defined(COMPILER_MSVC)
    // MSVC 固有の処理
    #endif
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

/** @} */

#endif /* COMPILER_H */
