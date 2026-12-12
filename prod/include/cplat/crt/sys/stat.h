/**
 *******************************************************************************
 *  @file           sys/stat.h
 *  @brief          stat 系の CRT 関数を抽象化する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/04/22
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

#ifndef CPLAT_CRT_SYS_STAT_H
#define CPLAT_CRT_SYS_STAT_H

#include <stdarg.h>
#include <sys/stat.h>
#include <cplat/base/compiler.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_CRT
 *  @{
 */

#ifndef CPLAT_FILE_STAT_T_DEFINED
    /** @cond */
    #define CPLAT_FILE_STAT_T_DEFINED
    /** @endcond */
    /*
     * OS / SDK が定義する stat 型の alias であるため、_t サフィックスを残す。
     * 例外の正本は app/general/docs/coding-guideline.md の「予約識別子の回避」節である。
     */
    #ifdef DOXYGEN
/**
 *  @brief  プラットフォーム固有のファイル情報構造体
 *          (Linux: `struct stat`、Windows: `struct _stat64`)。
 */
typedef struct stat cplat_file_stat_t;
    #elif defined(PLATFORM_LINUX)
typedef struct stat cplat_file_stat_t;
    #elif defined(PLATFORM_WINDOWS)
typedef struct _stat64 cplat_file_stat_t;
    #endif /* PLATFORM_ */
#endif     /* CPLAT_FILE_STAT_T_DEFINED */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          UTF-8 パスのファイル情報を取得します (`stat` / `_wstat64` ラッパー)。
     *  @param[out]     stat_out    ファイル情報の格納先。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      path        対象ファイルのパス (UTF-8)。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  Linux では `stat`、Windows では `_wstat64` を使用します。\n
     *  Windows で入力パスが不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。\n
     *  Windows の `_wstat64` は時刻欄を現地時刻経由で `time_t` へ変換するため、
     *  タイム ゾーン設定によっては Unix epoch UTC と秒部に差異が生じます。
     *  本関数は `GetFileAttributesExW` が返す UTC の `FILETIME` から秒部を取り直し、
     *  `st_atime` / `st_mtime` / `st_ctime` を Linux の `stat` と同じ Unix epoch UTC に揃えます。\n
     *  `GetFileAttributesExW` に失敗した場合は `_wstat64` の時刻欄をそのまま返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_stat(cplat_file_stat_t *stat_out, cplat_error *detail_out, const char *path);

    /**
     *  @brief          UTF-8 パスのディレクトリを作成します (`mkdir` / `_wmkdir` ラッパー)。
     *  @param[in]      path  作成するディレクトリのパス (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  Linux では `mkdir()` へ 0755 を指定し、プロセスの umask が適用されます。Windows では権限を指定しません。\n
     *  Windows で入力パスが不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。
     *
     *  @see            https://man7.org/linux/man-pages/man2/mkdir.2.html
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_mkdir(const char *path, cplat_error *detail_out);

    /*
     * 末尾が奇数個のバックスラッシュのコード スパンは Doxygen が直後へ入れる \endiskip と結合して
     * XML に endiskip が漏れるため、文字を続ける例で記述する。
     * see: https://doxygen.github.io/doxygen-docs/d6/d57/pg_cmds_int.html
     */
    /**
     *  @brief          UTF-8 パスのディレクトリを、存在しない中間ディレクトリも
     *                  含めて再帰的に作成します (`mkdir -p` 相当)。
     *  @param[in]      path  作成するディレクトリのパス (UTF-8)。NULL および空文字列を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  すでに存在するディレクトリは成功として扱います (べき等)。\n
     *  パスのいずれかの階層に、ディレクトリではないもの (通常ファイルなど) がある場合は、
     *  @ref CPLAT_ERR_UNKNOWN を返し、@p detail_out の要因を @ref CPLAT_CAUSE_NOT_A_DIRECTORY にします。\n
     *  ディレクトリの作成に失敗した場合は、その失敗の結果コードと詳細を返します。\n
     *  他プロセスによる競合生成は成功として扱います。\n
     *  失敗した場合も、それまでに作成した中間ディレクトリは削除しません。\n
     *  作成するディレクトリの権限は `cplat_mkdir()` と同じです。\n
     *  Windows で入力パスが不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。\n
     *  Windows では、`\\?\C:\...` または `\\.\...` で始まるパスの動作は保証しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_makedirs(const char *path, cplat_error *detail_out);

    /**
     *  @brief          UTF-8 パスの空のディレクトリを削除します (`rmdir` / `_wrmdir` ラッパー)。
     *  @param[in]      path  削除するディレクトリのパス (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUSY 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  ディレクトリが空でない場合、存在しない場合はいずれも失敗します。\n
     *  cplat_makedirs() のように中間ディレクトリを再帰的に削除することはありません。\n
     *  Windows で入力パスが不正な UTF-8 の場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_rmdir(const char *path, cplat_error *detail_out);

    /**
     *  @brief          書式指定パスのファイル情報を取得します。
     *  @param[out]     buf     ファイル情報の格納先。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format  パスを構築する printf 形式の書式文字列。
     *  @param[in]      ...     書式引数。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  書式展開後のパスを `cplat_stat()` へ渡します。\n
     *  Windows で不正な UTF-8 のパスが生成された場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_stat_fmt(cplat_file_stat_t *buf, cplat_error *detail_out, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 4)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          書式指定パスのファイル情報を取得します (`cplat_stat_fmt` の `va_list` 版)。
     *  @param[out]     buf     ファイル情報の格納先。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format  パスを構築する printf 形式の書式文字列。
     *  @param[in]      args    書式引数リスト。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  書式展開後のパスを `cplat_stat()` へ渡します。\n
     *  Windows で不正な UTF-8 のパスが生成された場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vstat_fmt(cplat_file_stat_t *buf, cplat_error *detail_out, const char *format,
                                               va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          書式指定パスのディレクトリを作成します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format  パスを構築する printf 形式の書式文字列。
     *  @param[in]      ...     書式引数。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  作成するディレクトリの権限は `cplat_mkdir()` と同じです。\n
     *  Windows で不正な UTF-8 のパスが生成された場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_mkdir_fmt(cplat_error *detail_out, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 2, 3)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          書式指定パスのディレクトリを作成します (`cplat_mkdir_fmt` の `va_list` 版)。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format  パスを構築する printf 形式の書式文字列。
     *  @param[in]      args    書式引数リスト。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_UNKNOWN の
     *                  いずれかを返します。
     *
     *  作成するディレクトリの権限は `cplat_mkdir()` と同じです。\n
     *  Windows で不正な UTF-8 のパスが生成された場合は置換せず、@ref CPLAT_ERR_INVALID_ENCODING
     *  (詳細 @c EILSEQ ) を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vmkdir_fmt(cplat_error *detail_out, const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 2, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          ファイル情報が通常ファイルを表すかを返します。
     *  @param[in]      file_stat  判定するファイル情報。NULL 可。
     *  @return         通常ファイルの場合は 1、それ以外は 0 を返します。
     *
     *  `cplat_stat()` で取得したファイル情報の種別を判定します。\n
     *  ディレクトリ、デバイス ファイル、その他の特殊ファイルはいずれも 0 になります。\n
     *  引数の値だけを参照し、ファイル システムへはアクセスしません。
     *  そのため本関数は共通結果コードの適用対象外であり、判定結果をそのまま返します。
     *
     *  Linux では `S_ISREG`、Windows では `_S_IFMT` と `_S_IFREG` の比較で判定します。\n
     *  `cplat_file_stat_t` は OS が定義する構造体の別名であるため、
     *  種別の判定に必要なマクロの差異を本関数が吸収します。
     *
     *  @attention      @p file_stat が NULL の場合は 0 を返します。
     *                  引数の妥当性を確認する用途には使用できません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_file_stat_is_regular(const cplat_file_stat_t *file_stat);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CRT_SYS_STAT_H */
