/**
 *******************************************************************************
 *  @file           stdio.h
 *  @brief          stdio 系の C 標準入出力関数を抽象化する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/04/22
 *
 *  C 標準ファイル I/O 関数をプラットフォーム差異なしで使用できるラッパーを提供します。\n
 *  ファイル パスを受け取る関数は UTF-8 文字列として扱い、Windows では内部で
 *  Unicode (_W 系関数) に変換します。\n
 *  出力パス (@p path_out 等) はプラットフォームによらず @ref PLATFORM_PATH_SEP (`"/"`) に
 *  統一されます。パス セパレーターの詳細な方針は @ref path.h を参照してください。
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

#ifndef CPLAT_CRT_STDIO_H
#define CPLAT_CRT_STDIO_H

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <cplat/base/compiler.h>
#include <cplat/base/error.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_CRT
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          標準入力から書式化データを読み取ります (`scanf` ラッパー)。
     *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[out]     ...     変換結果の格納先。
     *  @return         成功時は変換した項目数、失敗または EOF 時は EOF を返します。
     *
     *  `%s`、`%S`、`%[` で文字列を格納するときは、必ず宛先バッファー容量より小さい幅を指定してください。
     *  `%c`、`%C` は終端文字を追加しないため、指定幅以上の要素数を持つ宛先を渡してください。
     *  非信頼な標準入力は @ref cplat_line_buffer_read で 1 行を読み取ってから @ref cplat_sscanf で解析することを推奨します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  標準入力に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_scanf(const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(scanf, 1, 2)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          標準入力から書式化データを読み取ります (`cplat_scanf` の `va_list` 版)。
     *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      args    書式引数リスト。
     *  @return         成功時は変換した項目数、失敗または EOF 時は EOF を返します。
     *
     *  文字列とスキャン セットの変換には @ref cplat_scanf と同じ幅指定規約が適用されます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。\n
     *  標準入力に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vscanf(const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(scanf, 1, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          ストリームから書式化データを読み取ります (`fscanf` ラッパー)。
     *  @param[in]      stream  読み取り元ストリーム。NULL を渡してはなりません。
     *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[out]     ...     変換結果の格納先。
     *  @return         成功時は変換した項目数、失敗または EOF 時は EOF を返します。
     *
     *  `%s`、`%S`、`%[` で文字列を格納するときは、必ず宛先バッファー容量より小さい幅を指定してください。
     *  `%c`、`%C` は終端文字を追加しないため、指定幅以上の要素数を持つ宛先を渡してください。
     *  非信頼なストリーム入力は @ref cplat_line_buffer_read で 1 行を読み取ってから @ref cplat_sscanf で解析することを推奨します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_fscanf(FILE *stream, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(scanf, 2, 3)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          ストリームから書式化データを読み取ります (`cplat_fscanf` の `va_list` 版)。
     *  @param[in]      stream  読み取り元ストリーム。NULL を渡してはなりません。
     *  @param[in]      format  scanf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      args    書式引数リスト。
     *  @return         成功時は変換した項目数、失敗または EOF 時は EOF を返します。
     *
     *  文字列とスキャン セットの変換には @ref cplat_fscanf と同じ幅指定規約が適用されます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vfscanf(FILE *stream, const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(scanf, 2, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          バッファーへ書式化して書き込みます (`snprintf` の切り詰め検出付き版)。
     *
     *  `snprintf` と異なり、戻り値は書き込んだ文字数ではなく共通結果コードです。\n
     *  出力が @p dest に収まらない場合は切り詰めた結果を残さず、@p dest を空文字列にして
     *  @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *
     *  @param[out]     dest       書き込み先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      format     printf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      ...        書式引数。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  出力が @p dest に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  書式化そのものに失敗した場合は @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  書き込んだ文字数が必要な場合は、成功後に @p dest へ `strlen` を適用してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_snprintf(char *dest, size_t dest_size, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 4)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          バッファーへ書式化して書き込みます (@ref cplat_snprintf の `va_list` 版)。
     *  @param[out]     dest       書き込み先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。0 を渡してはなりません。
     *  @param[in]      format     printf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      args       書式引数リスト。
     *  @return         成功時は @ref CPLAT_OK 、引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  出力が @p dest に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  書式化そのものに失敗した場合は @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  切り詰め時の振る舞いは @ref cplat_snprintf と同じです。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vsnprintf(char *dest, size_t dest_size, const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 0)))
#endif /* COMPILER_GCC */
        ;

    /** @brief 1 行の安全上限の既定値 [byte] です (終端の NUL を含みます)。 */
    #define CPLAT_LINE_BUFFER_MAX_BYTES_DEFAULT 4096U

    /** @brief 1 行を保持する領域です。利用側は各項目を読み取るだけにしてください。 */
    typedef struct cplat_line_buffer
    {
        char *data;        /**< 読んだ行です。常に NUL で終わります。未確保の場合は NULL です。 */
        size_t length;     /**< 読んだ行の長さ [byte] です。改行と終端の NUL を含みません。 */
        size_t capacity;   /**< data の確保済みの大きさ [byte] です。 */
        size_t lines_read; /**< これまでに読んだ行の数です (上限を超えて読み捨てた行を含みます)。 */
    } cplat_line_buffer;

    /**
     *  @brief          メモリを確保せず、行の領域の全項目を 0 または NULL にします。
     *  @param[out]     buffer 初期化する領域。NULL は指定できません。
     *  @par            スレッド セーフ
     *  異なる領域に対して同時に実行できます。
     */
    CPLAT_EXPORT void CPLAT_API cplat_line_buffer_init(cplat_line_buffer *buffer);

    /**
     *  @brief          行の長さに合わせて領域を広げ、1 行を読みます。
     *
     *  ファイルはバイナリ モード ("rb") で開いてください。LF と CRLF を除去し、単独の CR は残します。
     *  改行のない最終行も返します。文字コードは検証しません。
     *  この領域で最初に読む行 (lines_read が 0) だけ、行頭の UTF-8 BOM を取り除きます。
     *  ファイルの先頭かどうかは判定しないため、途中から読み始めても最初の行が対象です。
     *  2 行目以降の BOM は残します。途中の NUL も length に含めるので、`strlen(data) != length` で検出できます。
     *  成功時と上限を超えた行を読み捨てたときに lines_read を 1 増やします。
     *  確保済みの領域は縮めずに再利用します。成功時以外は length を 0 にし、確保済みの data を空文字列にします。
     *
     *  @param[in,out]  buffer     初期化済みの領域。NULL は指定できません。使用後は @ref cplat_line_buffer_dispose で解放します。
     *  @param[in]      stream     入力ストリーム。NULL は指定できません。
     *  @param[in]      max_bytes  終端の NUL を含む今回の上限 [byte]。0 は @ref CPLAT_LINE_BUFFER_MAX_BYTES_DEFAULT (4096) です。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定できます。成功時は空の値を格納します。
     *  @return         1 行を読んだ場合は @ref CPLAT_OK 、読む行がない場合は @ref CPLAT_ERR_EOF を返します。
     *  @return         上限を超えると LF または入力の終わりまで読み捨て、@ref CPLAT_ERR_LIMIT_EXCEEDED を返します。
     *  @return         確保に失敗した場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。
     *  @return         buffer または stream が NULL、または max_bytes が 1 の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  @return         読み取りエラーでは errno (0 なら EIO) に対応する共通結果コードを返し、詳細を格納します。
     *  @par            スレッド セーフ
     *  異なるストリームと領域に対して同時に実行できます。共有する場合は呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_line_buffer_read(cplat_line_buffer *buffer, FILE *stream, size_t max_bytes,
                                                     cplat_error *detail_out);

    /**
     *  @brief          行の領域を解放し、全項目を 0 または NULL に戻します。破棄後も再び読み込めます。
     *  @param[in,out]  buffer 初期化済みの領域。NULL の場合は何もしません。
     *  @par            スレッド セーフ
     *  異なる領域に対して同時に実行できます。
     */
    CPLAT_EXPORT void CPLAT_API cplat_line_buffer_dispose(cplat_line_buffer *buffer);

    /**
     *  @brief          ストリームから 1 行を読み取ります (`fgets` の切り詰め検出付き版)。
     *
     *  `fgets` と異なり、行の切り詰めと EOF を戻り値で区別します。\n
     *  LF と CRLF を除去し、単独の CR は残します。BOM は取り除きません。
     *  行の途中に NUL があると C の文字列としては短く見えます。検出には @ref cplat_line_buffer_read を使ってください。
     *
     *  @param[out]     dest       行の格納先バッファー。NULL を渡してはなりません。
     *  @param[in]      dest_size  @p dest のサイズ [byte]。1 以上 `INT_MAX` 以下を指定してください。
     *  @param[in]      stream     読み取り元ストリーム。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         1 行を取得した場合は @ref CPLAT_OK を返します。
     *  @return         読み取る行がない場合は @ref CPLAT_ERR_EOF を返します。
     *  @return         引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  @return         行が @p dest に収まらない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。\n
     *                  このとき @p dest を空にし、LF または入力の終わりまで読み捨てます。
     *                  次の呼び出しでは次の行の先頭から読みます。
     *  @return         読み捨て中を含め、読み取りに失敗した場合は @p dest を空にし、
     *                  `errno` (0 の場合は `EIO`) に対応する共通結果コードを返します。
     *                  @p detail_out が NULL 以外の場合は詳細を格納します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_fgets(char *dest, size_t dest_size, FILE *stream, cplat_error *detail_out);

    /**
     *  @brief          UTF-8 パスでファイルを開きます (`fopen` ラッパー)。
     *  @param[in]      path       開くファイルのパス (UTF-8)。NULL を渡してはなりません。
     *  @param[in]      modes      fopen 互換のモード文字列 ("r"、"w"、"rb" など)。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時は FILE*、失敗時は NULL を返します。
     *
     *  Windows でパスに不正な UTF-8 が含まれる場合、@p detail_out に EILSEQ を記録し、結果コードは
     *  @ref CPLAT_ERR_INVALID_ENCODING になります。
     *
     *  @par            共有モード
     *  Linux では `fopen` は強制ロックを持たず常に共有可です。\n
     *  Windows では内部で `_wfsopen` を `_SH_DENYNO` 指定で呼び出し、他プロセス/スレッドからの
     *  読み書きを許可します ([cplat_open](@ref cplat_open) と同じ既定です)。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT FILE *CPLAT_API cplat_fopen(const char *path, const char *modes, cplat_error *detail_out);

    /**
     *  @brief          UTF-8 パスでストリームを再オープンします (`freopen` ラッパー)。
     *  @param[in]      path       再オープンするファイルのパス (UTF-8)。NULL を渡してはなりません。
     *  @param[in]      modes      freopen 互換のモード文字列 ("r"、"w"、"rb" など)。NULL を渡してはなりません。
     *  @param[in]      stream     再オープン対象のストリーム。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時は FILE*、失敗時は NULL を返します。
     *
     *  Windows でパスに不正な UTF-8 が含まれる場合、@p detail_out に EILSEQ を記録し、結果コードは
     *  @ref CPLAT_ERR_INVALID_ENCODING になります。
     *
     *  @par            共有モード
     *  Linux では `freopen` は強制ロックを持たず常に共有可です。\n
     *  Windows では内部で `_wfsopen` を `_SH_DENYNO` 指定で呼び出し、`_dup2` で @p stream の
     *  ファイル記述子に複製することで、共有可能な新ファイルへの再オープンを実現します。
     *  FILE* 内部状態のテキスト/バイナリ モード フラグは元の @p stream のまま引き継がれるため、
     *  再オープン時に異なるモードを指定する用途には推奨しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT FILE *CPLAT_API cplat_freopen(const char *path, const char *modes, FILE *stream,
                                               cplat_error *detail_out);

    /**
     *  @brief          ストリームを閉じます (`fclose` ラッパー)。
     *  @param[in]      stream     閉じるストリーム。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時は 0、失敗時は EOF を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream を複数スレッドで同時に閉じる操作は二重クローズとなるため、同一 @p stream に対する操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_fclose(FILE *stream, cplat_error *detail_out);

    /**
     *  @brief          ストリームのバッファーを反映します (`fflush` ラッパー)。
     *  @param[in]      stream     対象のストリーム。NULL の場合は開いている全出力ストリームを対象にします。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時は 0、失敗時は EOF を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_fflush(FILE *stream, cplat_error *detail_out);

    /**
     *  @brief          ストリームから要素を読み取ります (`fread` ラッパー)。
     *  @param[out]     buffer     読み取り先。@p size > 0 かつ @p count > 0 のときは NULL を渡してはなりません。
     *  @param[in]      size       1 要素のバイト数。
     *  @param[in]      count      読み取る要素数。
     *  @param[in]      stream     読み取り元ストリーム。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時およびファイル終端時は空の値を格納します。
     *  @return         読み取った要素数を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT size_t CPLAT_API cplat_fread(void *buffer, size_t size, size_t count, FILE *stream,
                                              cplat_error *detail_out);

    /**
     *  @brief          ストリームへ要素を書き込みます (`fwrite` ラッパー)。
     *  @param[in]      buffer     書き込むデータ。@p size > 0 かつ @p count > 0 のときは NULL を渡してはなりません。
     *  @param[in]      size       1 要素のバイト数。
     *  @param[in]      count      書き込む要素数。
     *  @param[in]      stream     書き込み先ストリーム。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         書き込んだ要素数を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT size_t CPLAT_API cplat_fwrite(const void *buffer, size_t size, size_t count, FILE *stream,
                                               cplat_error *detail_out);

    /**
     *  @brief          UTF-8 パスのファイルを削除します (`remove` / `_wremove` ラッパー)。
     *  @param[in]      path  削除するファイルのパス (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時は 0、失敗時は -1 を返します。
     *
     *  Windows でパスに不正な UTF-8 が含まれる場合、@p detail_out に EILSEQ を記録し、結果コードは
     *  @ref CPLAT_ERR_INVALID_ENCODING になります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_remove(const char *path, cplat_error *detail_out);

    /**
     *  @brief          UTF-8 パスのファイルを改名します (`rename` / `MoveFileExW` ラッパー)。
     *  @param[in]      oldpath  変更前のパス (UTF-8)。NULL を渡してはなりません。
     *  @param[in]      newpath  変更後のパス (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時は 0、失敗時は -1 を返します。
     *
     *  Windows では `MoveFileExW` に `MOVEFILE_REPLACE_EXISTING` を指定して呼び出すため、
     *  @p newpath がすでに存在する場合は上書きします。\n
     *  Windows でいずれかのパスに不正な UTF-8 が含まれる場合、@p detail_out に EILSEQ を記録し、結果コードは
     *  @ref CPLAT_ERR_INVALID_ENCODING になります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_rename(const char *oldpath, const char *newpath, cplat_error *detail_out);

    /**
     *  @brief          ストリームへ書式化出力します (`fprintf` ラッパー)。
     *  @param[in]      stream  出力先のストリーム。NULL を渡してはなりません。
     *  @param[in]      format  printf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      ...     書式引数。
     *  @return         書き込んだ文字数を返します。失敗時は負値を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_fprintf(FILE *stream, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 2, 3)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          ストリームへ書式化出力します (`cplat_fprintf` の `va_list` 版)。
     *  @param[in]      stream  出力先のストリーム。NULL を渡してはなりません。
     *  @param[in]      format  printf 形式の書式文字列。NULL を渡してはなりません。
     *  @param[in]      args    書式引数リスト。
     *  @return         書き込んだ文字数を返します。失敗時は負値を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vfprintf(FILE *stream, const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 2, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          ストリーム位置を移動します (64bit 対応 `fseek` ラッパー)。
     *  @param[in]      stream  対象のストリーム。NULL を渡してはなりません。
     *  @param[in]      offset  移動量 [byte]。
     *  @param[in]      whence  基点 (SEEK_SET、SEEK_CUR、SEEK_END)。
     *  @return         成功時は 0、失敗時は -1 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_fseek(FILE *stream, int64_t offset, int whence);

    /**
     *  @brief          ストリームの現在位置を取得します (64bit 対応 `ftell` ラッパー)。
     *  @param[in]      stream  対象のストリーム。NULL を渡してはなりません。
     *  @return         成功時は現在位置 [byte]、失敗時は -1 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なるストリームに対する呼び出しは同時に実行できます。\n
     *  同一 @p stream に対する並行操作は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int64_t CPLAT_API cplat_ftell(FILE *stream);

    /**
     *  @brief          書式指定パスでファイルを開きます。
     *  @param[in]      modes      fopen 互換のモード文字列。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format     パスを構築する printf 形式の書式文字列。
     *  @param[in]      ...        書式引数。
     *  @return         成功時は FILE*、失敗時は NULL を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT FILE *CPLAT_API cplat_fopen_fmt(const char *modes, cplat_error *detail_out, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 4)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          書式指定パスでファイルを開きます (`cplat_fopen_fmt` の `va_list` 版)。
     *  @param[in]      modes      fopen 互換のモード文字列。NULL を渡してはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format     パスを構築する printf 形式の書式文字列。
     *  @param[in]      args       書式引数リスト。
     *  @return         成功時は FILE*、失敗時は NULL を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT FILE *CPLAT_API cplat_vfopen_fmt(const char *modes, cplat_error *detail_out, const char *format,
                                                  va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 3, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          書式指定パスのファイルを削除します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format  パスを構築する printf 形式の書式文字列。
     *  @param[in]      ...     書式引数。
     *  @return         成功時は 0、失敗時は -1 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_remove_fmt(cplat_error *detail_out, const char *format, ...)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 2, 3)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          書式指定パスのファイルを削除します (`cplat_remove_fmt` の `va_list` 版)。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @param[in]      format  パスを構築する printf 形式の書式文字列。
     *  @param[in]      args    書式引数リスト。
     *  @return         成功時は 0、失敗時は -1 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_vremove_fmt(cplat_error *detail_out, const char *format, va_list args)
#if defined(COMPILER_GCC)
        __attribute__((format(printf, 2, 0)))
#endif /* COMPILER_GCC */
        ;

    /**
     *  @brief          一意な一時ファイルを atomic に作成し、指定されたモードで開きます。
     *  @param[in]      prefix       ファイル名先頭につける識別子 (UTF-8)。NULL 可。
     *                               NULL または空文字列の場合は、既定の接頭辞 `cu_` を使います。
     *                               4 文字以上を渡した場合は、UTF-8 の文字の境界で先頭 3 文字を採用します。
     *                               Windows では UTF-16 へ変換し、サロゲート ペアを 1 文字として数えます。
     *                               両 OS とも、切り詰める前の prefix 全体を UTF-8 として検査します。
     *                               不正な UTF-8 の場合は一時ファイルを作成せずに NULL を返し、@p detail_out に
     *                               errno ドメインの EILSEQ (@ref CPLAT_ERR_INVALID_ENCODING) を格納します。
     *  @param[in]      modes        fopen 互換のモード文字列 ("wb", "w", "w+b" など)。
     *                               NULL を渡した場合は NULL を返し、@p detail_out に errno ドメインの
     *                               EINVAL を格納します。
     *                               一時ファイルは常に新規作成のため "r"/"rb" は意味を持ちませんが、
     *                               API 層での制限は課しません。
     *  @param[out]     path_out     生成された一時ファイル絶対パス (UTF-8) の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size    @p path_out のサイズ [byte]。0 を渡してはなりません。PLATFORM_PATH_UTF8_MAX 以上を推奨します。
     *  @param[out]     detail_out   エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         成功時はオープンされた FILE*、失敗時は NULL を返します。
     *
     *  Windows でパスまたは @p prefix の UTF-8/UTF-16 変換に失敗した場合は置換せず、@p detail_out に詳細を記録します。
     *  不正な文字コードの場合、結果コードは @ref CPLAT_ERR_INVALID_ENCODING です。
     *
     *  Linux 環境では TMPDIR (未設定なら "/tmp") に "{prefix}XXXXXX" のテンプレートで
     *  mkostemp() によりファイルを atomic に作成し、その fd を fdopen(@p modes) で FILE* に
     *  変換します。\n
     *  @p modes に "w"/"w+" を指定しても fdopen() の仕様上ファイルの切り詰めは発生しません。
     *  mkostemp() が新規作成したファイルは常に空のため、実用上の影響はありません。\n
     *  Windows 環境では `GetTempPath2W()` (利用できる場合) または `GetTempPathW()` で一時ディレクトリを取得し、
     *  "{prefix}" と暗号論的乱数の 16 進表記 (16 文字) と ".tmp" を連結した名前で、`CreateFileW()` の
     *  `CREATE_NEW` 指定により空のファイルを atomic に作成します (名前が衝突した場合は別の名前で最大 16 回まで試行します)。
     *  作成したファイルを `_wfsopen()` により `_SH_DENYNO` 指定で開きます。\n
     *  `GetTempPath2W()` がある Windows で SYSTEM アカウントのプロセスとして実行する場合、一時ディレクトリは
     *  環境変数 `SystemTemp` の値、未設定時は既定のシステム用一時ディレクトリ (`C:\\Windows\\SystemTemp`) に
     *  なります。SYSTEM 以外のアカウント (管理者へ昇格した通常の利用者のプロセスを含む) は `GetTempPathW()` と
     *  同じ規則に従います。\n
     *  ただし、環境変数 `TMP` (未設定または空なら `TEMP`) の完全なパスが、末尾の区切りを含めて 262 文字以上の
     *  場合は、OS の関数を呼ばずにそのパスを使います。長いパスを宣言したプロセスでは、この場合に OS の関数が
     *  戻らないためです。このとき SYSTEM アカウントのプロセスでも、`SystemTemp` ではなく `TMP` (または `TEMP`)
     *  の値を使います (cplat_path_get_temp_dir() と同じ規則です)。\n
     *  一時ファイルの完全なパスが 248 文字以上になる場合は、OS へ渡すときだけ拡張パスの接頭辞を付けて作成します
     *  (ドライブのパスは `\\?\C:\...`、UNC のパスは `\\?\UNC\server\share\...`)。
     *  see: https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation \n
     *  @p path_out には、接頭辞のない通常の形 (`C:/...`、`//server/share/...`) で、区切り文字を `'/'` へ正規化した
     *  結果が格納されます。長さによらず同じ形で、cplat の API へそのまま渡せます。
     *  @p path_size が変換結果に足りない場合は、作成したファイルを削除して NULL を返します。\n
     *  呼び出し元は不要になったら cplat_fclose() でクローズし、
     *  必要なら cplat_remove() でファイルを削除する責任があります。
     *  返されたパスは、Windows でも長さによらず cplat_remove() へそのまま渡せます。
     *
     *  @par            共有モード
     *  Linux では `fdopen` 経由のため強制ロックを持たず常に共有可です。\n
     *  Windows でも `_wfsopen` を `_SH_DENYNO` 指定で呼び出すため、他プロセス/スレッドからの
     *  読み書きを許可します ([cplat_fopen](@ref cplat_fopen) と同じ既定です)。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では環境変数 `TMPDIR`、Windows 環境では `TMP` と `TEMP` を参照します。\n
     *  他スレッドが環境変数を同時に変更しない場合は、同時に実行できます。\n
     *  他スレッドが同時に環境変数を変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT FILE *CPLAT_API cplat_fopen_temp(const char *prefix, const char *modes, char *path_out,
                                                  size_t path_size, cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CRT_STDIO_H */
