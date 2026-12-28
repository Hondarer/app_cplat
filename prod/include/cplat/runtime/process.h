/**
 *******************************************************************************
 *  @file           process.h
 *  @brief          プロセス情報を取得する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/06/07
 *
 *  現在のプロセスの情報取得、および子プロセスの起動・待機・強制終了を提供するヘッダー。
 *
 *  待機を伴う API の設計原則は @ref sync.h を参照してください。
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

#ifndef CPLAT_PROCESS_H
#define CPLAT_PROCESS_H

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/cplat_export.h>
#include <cplat/runtime/process_priority.h>

/**
 *  @ingroup        CPLAT_RUNTIME
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /*
     * 末尾が奇数個のバックスラッシュのコード スパンは Doxygen が直後へ入れる \endiskip と結合して
     * XML に endiskip が漏れるため、文字を続ける例で記述する。
     * see: https://doxygen.github.io/doxygen-docs/d6/d57/pg_cmds_int.html
     */
    /**
     *  @brief          現在のプロセスの実行ファイル本体の絶対パスを取得します。
     *  @param[out]     path_out      絶対パス (UTF-8) の格納先。NULL を渡してはなりません。
     *  @param[in]      path_size     @p path_out のサイズ [byte]。0 を渡してはなりません。
     *  @retval         CPLAT_OK                    実行ファイルのパスを取得しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p path_out が NULL、または @p path_size が 0 です。
     *  @retval         CPLAT_ERR_BUFFER_TOO_SMALL  @p path_out の容量が不足しています。
     *  @retval         CPLAT_ERR_OUT_OF_MEMORY     中間バッファーのメモリ確保に失敗しました。
     *  @retval         CPLAT_ERR_INVALID_ENCODING  Windows の実行ファイル パスが不正な UTF-16 です。
     *  @retval         CPLAT_ERR_UNSUPPORTED       現在のプラットフォームをサポートしていません。
     *  @return         上記以外の失敗時は、OS エラーを変換した共通結果コードを返します。
     *
     *  cplat_module_get_path() が関数アドレスの所属モジュールを返す (Windows では
     *  DLL を指しうる) のに対し、本関数は常にプロセス本体の実行ファイルのパスを返します。\n
     *  返されるパスは UTF-8 文字列で、パス セパレーターは '/' に統一されます。\n
     *  メモリを確保できない場合は @ref CPLAT_ERR_OUT_OF_MEMORY を返します。\n
     *  Windows では OS の拡張パス上限 (32767 文字) までの非 ASCII パスを取得できます。
     *  `\\?\C:\...` のような拡張パス接頭辞を含むパスも区切り文字は `'/'` へ正規化されるため (`//?/C:/...`)、
     *  そのまま Win32 のファイル API へ渡すことはできません。
     *  不正な UTF-16 は置換せず @ref CPLAT_ERR_INVALID_ENCODING を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_get_executable_path(char *path_out, size_t path_size);

    /**
     *  @brief          現在のプロセスの PID (プロセス ID) を取得します。
     *  @return         現在のプロセスの PID。
     *
     *  プロセスを識別する数値を必要とする場合に使用します。\n
     *  ログ出力やロック ファイル名の一意化などの記録に加え、処理が特定のプロセスで実行中かの判定にも使用できます。\n
     *  プロセスの生成・待機・終了操作には、本関数の戻り値ではなく cplat_process_start() が
     *  返すハンドル (@ref cplat_process) を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT uint32_t CPLAT_API cplat_process_get_pid(void);

    /**
     *  @brief          現在のスレッドの TID (スレッド ID) を取得します。
     *  @return         現在のスレッドの TID。
     *
     *  スレッドを識別する数値を必要とする場合に使用します。\n
     *  ログ出力などの記録に加え、処理が特定のスレッドで実行中かの判定にも使用できます。\n
     *  スレッドの生成・待機・切り離し操作には、本関数の戻り値ではなく cplat_thread_create() が
     *  返すハンドル (@ref cplat_thread) を使用してください。\n
     *  返る値は OS がスレッドへ割り当てた識別子であり、同時に存在するスレッドの間で一意です。\n
     *  終了したスレッドの識別子は、OS が後続のスレッドへ再び割り当てる場合があります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT uint32_t CPLAT_API cplat_process_get_tid(void);

/** @brief cplat_process_run_sync() が期限切れによる強制終了の後に終了を待つ上限 [ms]。 */
#define CPLAT_PROCESS_TERMINATE_WAIT_MS 3000

    /** @brief 子プロセスの標準入出力ハンドルの扱い。 */
    typedef enum cplat_process_stdio_mode
    {
        CPLAT_PROCESS_STDIO_INHERIT = 0,       /**< 親プロセスの標準ハンドルを継承します。 */
        CPLAT_PROCESS_STDIO_NULL_DEVICE = 1,   /**< null device へ接続します。 */
        CPLAT_PROCESS_STDIO_NATIVE_HANDLE = 2, /**< native_handle で指定した OS ハンドルを使います。 */
        CPLAT_PROCESS_STDIO_CALLBACK =
            3 /**< 出力を `output_fn` へ渡します。同期の実行の標準出力と標準エラー出力だけで使えます。 */
    } cplat_process_stdio_mode;
    static_assert(sizeof(cplat_process_stdio_mode) == sizeof(int), "cplat_process_stdio_mode must be int-sized");

    /** @brief 強制終了と終了の依頼が及ぶ範囲。 */
    typedef enum cplat_process_termination_scope
    {
        CPLAT_PROCESS_TERMINATION_SCOPE_CHILD = 0,      /**< 直接の子だけ (既定)。 */
        CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS = 1 /**< 子孫まで。 */
    } cplat_process_termination_scope;
    static_assert(sizeof(cplat_process_termination_scope) == sizeof(int),
                  "cplat_process_termination_scope must be int-sized");

    /** @brief OS が直接実行できないファイルの扱い。 */
    typedef enum cplat_process_shell_route
    {
        CPLAT_PROCESS_SHELL_ROUTE_NEVER = 0,              /**< シェルへ回しません (既定)。 */
        CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE = 1 /**< 直接実行できないファイルだけをシェルへ回します。 */
    } cplat_process_shell_route;
    static_assert(sizeof(cplat_process_shell_route) == sizeof(int), "cplat_process_shell_route must be int-sized");

    /**
     *  @brief  子プロセスの起動に失敗した段階。
     *
     *  起動する関数が失敗した場合に、どの処理で失敗したかを表します。値の大きさは、段階が進む順を表しません。\n
     *  完了を待つ関数が起動の後に失敗した場合 (期限切れや待機の失敗) は、@ref CPLAT_PROCESS_START_STAGE_NONE です。
     *  戻り値が失敗で段階が NONE の場合は、子プロセスは起動しています。
     */
    typedef enum cplat_process_start_stage
    {
        CPLAT_PROCESS_START_STAGE_NONE = 0, /**< 子プロセスを起動できた。 */
        CPLAT_PROCESS_START_STAGE_PREPARE =
            1, /**< 引数の検査、メモリの確保、プロセスの複製、プロセス グループやジョブの用意。 */
        CPLAT_PROCESS_START_STAGE_IDENTITY = 2,          /**< ユーザーの切り替え、ログオン、ユーザーの環境の用意。 */
        CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY = 3, /**< 作業ディレクトリの変更。 */
        CPLAT_PROCESS_START_STAGE_STDIO = 4,             /**< 標準入出力の設定。 */
        CPLAT_PROCESS_START_STAGE_EXECUTE = 5,           /**< プログラムの実行。 */
        CPLAT_PROCESS_START_STAGE_PRIORITY = 6           /**< 優先度の設定。 */
    } cplat_process_start_stage;
    static_assert(sizeof(cplat_process_start_stage) == sizeof(int), "cplat_process_start_stage must be int-sized");

    /** @brief 子プロセスの終わり方の種別。 */
    typedef enum cplat_process_exit_kind
    {
        CPLAT_PROCESS_EXIT_KIND_NONE = 0,    /**< 終了していない、起動していない、または値を取得できない。 */
        CPLAT_PROCESS_EXIT_KIND_EXITED = 1,  /**< プログラムが終了コードを返した。 */
        CPLAT_PROCESS_EXIT_KIND_ABNORMAL = 2 /**< 異常終了した。 */
    } cplat_process_exit_kind;
    static_assert(sizeof(cplat_process_exit_kind) == sizeof(int), "cplat_process_exit_kind must be int-sized");

    /**
     *  @brief          子プロセスの終了の値です。
     *
     *  Table: 種別ごとの値
     *
     *  | `kind` | `exit_code` | `abnormal_code` |
     *  | --- | --- | --- |
     *  | @ref CPLAT_PROCESS_EXIT_KIND_NONE | `EXIT_FAILURE` | 0 |
     *  | @ref CPLAT_PROCESS_EXIT_KIND_EXITED | プログラムが返した終了コード | 0 |
     *  | @ref CPLAT_PROCESS_EXIT_KIND_ABNORMAL | `EXIT_FAILURE` | 異常終了の原因の値 |
     *
     *  成功かどうかは、関数の戻り値が @ref CPLAT_OK で、`exit_code` が 0 であることで判定できます。
     *  異常終了では `exit_code` が `EXIT_FAILURE` になるため、成功と誤りません。\n
     *  利用者が 0 で初期化しただけの構造体は、`kind` が @ref CPLAT_PROCESS_EXIT_KIND_NONE 、`exit_code` が 0 です。
     *  `exit_code` を読む前に、関数の戻り値または `kind` を確かめてください。
     *
     *  @par            Linux での値
     *  - `exit_code`: 終了コードの下位 8 ビット (0 から 255) です。`return -1;` は 255 になります。
     *  - `abnormal_code`: プロセスを終了させたシグナルの番号です。不正なメモリの参照は 11、強制終了は 9 です。
     *    コア ダンプの有無は返しません。\n
     *  see: https://man7.org/linux/man-pages/man2/wait.2.html
     *
     *  @par            Windows での値
     *  @parblock
     *  OS は、プログラムが返した値と異常終了の原因の値を区別しません。cplat は、終了の値から種別を推定します。
     *  次の表の値を異常終了とし、`abnormal_code` に OS の値をそのまま格納します。
     *
     *  Table: Windows で異常終了とみなす値
     *
     *  | 値 | 意味 |
     *  | --- | --- |
     *  | `0xC0000000` から `0xCFFFFFFF` | マイクロソフトが決めたエラー番号。不正なメモリの参照 (`0xC0000005`)、Ctrl+C による終了 (`0xC000013A`) など |
     *  | `0xE0000000` から `0xEFFFFFFF` | マイクロソフト以外が決めたエラー番号。C++ と .NET の例外、cplat による強制終了 (`0xE0435054`) など |
     *  | `0x80000001` から `0x80000004` | OS が知らせる例外 (ブレークポイントなど) |
     *  | `0x80131623` | .NET のプログラムが、`FailFast` などで自分を止めた |
     *  | `0x40010004` | デバッガーがプロセスを終了させた |
     *
     *  ほかの値は通常の終了とし、`exit_code` に、同じビットを `int` として読んだ値を格納します。
     *  `0xFFFFFFFF` は -1 です。0 以外の値が 0 になることはありません。\n
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getexitcodeprocess
     *  see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/87fba13e-bf06-450e-83b1-9241dc81e781
     *  @endparblock
     *
     *  @par            Windows で種別の推定が外れる場合
     *  次の場合は、`kind` が実際の終わり方と異なります。どの場合も、OS の値は `exit_code` か `abnormal_code` に残ります。
     *  - デバッグ版の `abort()` と、捕まえられなかった C++ の例外: 値が 3 のため、
     *    @ref CPLAT_PROCESS_EXIT_KIND_EXITED になります。エラー報告を使わない設定の `abort()` も同じです。
     *  - ほかのプログラムによる強制終了: 止めた側が指定した値で決まります。1 の場合は、`return 1;` と区別できません。
     *  - 外側のジョブを閉じたことによる終了: 値が 0 になり、成功と区別できません。
     *    cplat のジョブは、閉じても子プロセスを止めないため、cplat の処理では起きません。
     *  - 先頭が `C` か `E` の 8 桁の番号を、終了コードとして自分で返すプログラム:
     *    @ref CPLAT_PROCESS_EXIT_KIND_ABNORMAL になります。
     */
    typedef struct cplat_process_exit_status
    {
        cplat_process_exit_kind kind; /**< 終わり方の種別。 */
        int exit_code;                /**< 通常の終了では終了コード。ほかでは `EXIT_FAILURE`。 */
        uint32_t abnormal_code;       /**< 異常終了では、Linux はシグナル番号、Windows は OS の値。ほかでは 0。 */
    } cplat_process_exit_status;

    /** @brief 取り込んだ出力の出力元。 */
    typedef enum cplat_process_output_stream
    {
        CPLAT_PROCESS_OUTPUT_STREAM_STDOUT = 1, /**< 標準出力。 */
        CPLAT_PROCESS_OUTPUT_STREAM_STDERR = 2  /**< 標準エラー出力。 */
    } cplat_process_output_stream;
    static_assert(sizeof(cplat_process_output_stream) == sizeof(int), "cplat_process_output_stream must be int-sized");

    /**
     *  @brief          取り込んだ出力を受け取るコールバックです。
     *  @param[in]      stream   出力元。
     *  @param[in]      data     子プロセスが書き込んだバイト列。NUL 終端しません。
     *  @param[in]      size     @p data の大きさ [byte]。1 以上です。
     *  @param[in]      context  `cplat_process_options` の `output_context`。
     *
     *  同期の実行を呼び出したスレッドから呼び出されます。\n
     *  1 回に渡す範囲は、子プロセスの書き込みの単位と一致しません。
     *  標準出力と標準エラー出力の間の順序は保証しません。
     */
    typedef void (*cplat_process_output_fn)(cplat_process_output_stream stream, const char *data, size_t size,
                                            void *context);

    /**
     *  @brief          子プロセスの標準入出力指定です。
     *
     *  Linux では @p native_handle をファイル記述子、Windows では HANDLE として扱います。\n
     *  呼び出し側が渡した native handle の所有権は移動しません。
     */
    typedef struct cplat_process_stdio
    {
        cplat_process_stdio_mode mode; /**< 標準入出力の扱い。 */
        unsigned int pad;              /**< x64 で native_handle のアラインメントを明示するパディング。 */
        intptr_t native_handle;        /**< OS ネイティブ ハンドル。 */
    } cplat_process_stdio;

/** @brief 起動先のユーザーのプロファイルと環境変数を用意する。 */
#define CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT 0x00000001U

    /**
     *  @brief          子プロセスを動かすユーザーの指定です。ゼロ初期化は現在のユーザーを表します。
     *
     *  `token` が NULL の場合は現在のユーザーで起動します (`flags` と `pad` は 0 にします)。\n
     *  `token` が NULL 以外の場合は、そのトークンのユーザーで起動します。\n
     *  `flags` に @ref CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT を指定すると、
     *  起動先のユーザーの環境を用意します。\n
     *  `pad` は明示的なパディングで、常に 0 を指定します。\n
     *  Windows で名前とパスワードを指定して起動する場合は、`<cplat/runtime/process_windows.h>` の
     *  `cplat_process_windows_start_with_logon()` を使用してください。
     */
    typedef struct cplat_process_identity
    {
        const cplat_account_token *token; /**< 起動するユーザーのトークン。NULL は現在のユーザー。所有権は移動しません。 */
        unsigned int flags;               /**< CPLAT_PROCESS_IDENTITY_FLAG_* の論理和。token が NULL の場合は 0。 */
        unsigned int pad;                 /**< 明示的なパディング。常に 0 を指定する。 */
    } cplat_process_identity;

    /**
     *  @brief          子プロセス起動オプションです。
     *
     *  ゼロ初期化の指定は、Windows のバッチ ファイルの扱いを除き、子孫の管理、シェルへの回送、出力の取り込み、
     *  優先度の指定を行わない起動を表します。
     *
     *  Table: 子孫の管理、シェルへの回送、出力の取り込み、優先度の項目
     *
     *  | 項目 | ゼロ初期化の意味 | 内容 |
     *  | --- | --- | --- |
     *  | `termination_scope` | 直接の子だけ | @ref CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS を指定すると、子を独立したプロセス グループ (Linux) またはジョブ (Windows) に入れて起動します。 |
     *  | `termination_grace_period` | 0 (依頼せずに強制終了) | 終了の依頼から強制終了までの猶予時間です。0 以上の有限の値を指定します。0 より大きい値は、`termination_scope` が DESCENDANTS の場合だけ指定できます。 |
     *  | `shell_route` | シェルへ回さない | @ref CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE を指定すると、OS が直接実行できないファイルをシェル経由で実行します。 |
     *  | `output_fn` | NULL (取り込まない) | `stdout_spec` または `stderr_spec` の `mode` が @ref CPLAT_PROCESS_STDIO_CALLBACK の場合に、出力を受け取るコールバックです。 |
     *  | `output_context` | NULL | `output_fn` へ渡す任意のポインターです。 |
     *  | `priority` | 指定しない | 子プロセスの優先度です。0、1 から 40、101 から 199 を指定します。値の意味は `<cplat/runtime/process_priority.h>` を参照してください。 |
     *
     *  構造体の大きさは版により変わるため、利用側は cplat の版に合わせて再コンパイルします。
     */
    typedef struct cplat_process_options
    {
        char *const *argv;          /**< コマンドと引数の配列 (NULL 終端)。NULL を渡してはなりません。 */
        char *const *env_overrides; /**< 追加・上書きする KEY=VALUE 配列 (NULL 終端)。NULL 可。 */
        /**
         *  作業ディレクトリ。NULL の場合は親の作業ディレクトリを継承します。\n
         *  Windows では、拡張パスの接頭辞を付けても長いパスを受け付けないため、MAX_PATH 以上のパスを指定できません。
         */
        const char *working_directory;
        cplat_process_stdio stdin_spec;  /**< stdin 指定。 */
        cplat_process_stdio stdout_spec; /**< stdout 指定。 */
        cplat_process_stdio stderr_spec; /**< stderr 指定。 */
        cplat_process_identity identity; /**< 子プロセスを動かすユーザーの指定。ゼロ初期化は現在のユーザーです。 */
        cplat_process_termination_scope termination_scope; /**< 強制終了と終了の依頼が及ぶ範囲。 */
        cplat_process_shell_route shell_route;             /**< OS が直接実行できないファイルの扱い。 */
        cplat_timespan termination_grace_period;           /**< 終了の依頼から強制終了までの猶予時間。 */
        cplat_process_output_fn output_fn;                 /**< 出力を受け取るコールバック。NULL 可。 */
        void *output_context;                              /**< `output_fn` へ渡す任意のポインター。NULL 可。 */
        int priority;                                      /**< 優先度 (`CPLAT_PROCESS_PRIORITY_*`)。0 は指定しない。 */
        int pad;                                           /**< 明示的なパディング。値は参照しません。 */
    } cplat_process_options;

    typedef struct cplat_process cplat_process; /**< 子プロセス ハンドル。 */

    /**
     *  @brief          子プロセスを起動します。
     *  @param[in]      options      起動オプション。NULL を渡してはなりません。
     *  @param[out]     process_out  起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *  @param[out]     stage_out    失敗した段階の格納先。NULL 可。成功した場合は
     *                  @ref CPLAT_PROCESS_START_STAGE_NONE を格納します。
     *  @param[out]     detail_out   エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時および OS の関数の失敗以外の結果では空の値を格納します。
     *  @retval         CPLAT_OK                    子プロセスを起動しました。プログラムの実行が始まっています。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  引数または @p options の `identity` 、`priority` が不正です。
     *                                              標準入出力のいずれかに @ref CPLAT_PROCESS_STDIO_CALLBACK を
     *                                              指定しました。子孫の管理とシェルへの回送の項目が不正です。
     *                                              Windows で、バッチ ファイルへ渡すパスまたは引数が、拒否する文字を
     *                                              含みます。
     *  @retval         CPLAT_ERR_UNSUPPORTED       Windows で、`shell_route` が NEVER のままバッチ ファイルを
     *                                              指定しました。
     *  @retval         CPLAT_ERR_NOT_FOUND         プログラムまたは作業ディレクトリがありません。
     *                                              どちらかは @p stage_out で分かります。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED プログラムを実行する権限、`identity.token` のユーザーで起動する
     *                                              権限、または `priority` の優先度にする権限がありません。
     *                                              どれかは @p stage_out で分かります。プログラムは起動しません。
     *  @retval         CPLAT_ERR_OUT_OF_MEMORY     メモリの確保に失敗しました。
     *  @return         上記以外の失敗時は、OS の失敗に対応する結果コードを返します。
     *
     *  @par            起動の失敗
     *  @parblock
     *  プログラムを実行できなかった場合は、失敗を返します。失敗した子プロセスは残りません。
     *  診断は標準エラー出力に出しません。\n
     *  OS の関数が失敗した場合は、@p detail_out とスレッド ローカルの直前値 (cplat_error_get_last()) に同じ詳細を
     *  記録し、成功時および OS の関数の失敗以外の結果では両方をクリアします。
     *
     *  Table: 主な失敗と段階
     *
     *  | 状況 | 戻り値 | 段階 |
     *  | --- | --- | --- |
     *  | プログラムがない | @ref CPLAT_ERR_NOT_FOUND | @ref CPLAT_PROCESS_START_STAGE_EXECUTE |
     *  | 実行する権限がない | @ref CPLAT_ERR_PERMISSION_DENIED | @ref CPLAT_PROCESS_START_STAGE_EXECUTE |
     *  | 作業ディレクトリがない | @ref CPLAT_ERR_NOT_FOUND | @ref CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY |
     *  | ユーザーを切り替える権限がない | @ref CPLAT_ERR_PERMISSION_DENIED | @ref CPLAT_PROCESS_START_STAGE_IDENTITY |
     *  | 標準入出力に渡したハンドルが開いていない | @ref CPLAT_ERR_UNKNOWN | @ref CPLAT_PROCESS_START_STAGE_STDIO |
     *  | 指定した優先度にする権限がない | @ref CPLAT_ERR_PERMISSION_DENIED | @ref CPLAT_PROCESS_START_STAGE_PRIORITY |
     *  @endparblock
     *
     *  @par            Linux で戻るまでの時間
     *  Linux の本関数は、プログラムの実行が始まるまで戻りません。次の場合に、長くなることがあります。
     *  - 応答のないネットワーク上のプログラムを実行する場合など。cplat_process_run_sync() の期限では
     *    打ち切れません。
     *  - cplat を使わない処理が、同時に `fork()` だけをしてプログラムを実行しない場合。その子プロセスも、
     *    本関数が結果を受け取るパイプを持つため、その子プロセスが終わるまで戻らないことがあります。
     *
     *  Windows では @p options 内の引数、環境変数上書き、作業ディレクトリを UTF-16 へ厳密に変換します。
     *  UTF-8 として不正な入力は置換せず @ref CPLAT_ERR_INVALID_ENCODING を返します。
     *
     *  @par            起動ユーザーの指定
     *  `options->identity` で、子プロセスを動かすユーザーを指定します。ゼロ初期化の指定は、現在のユーザーで起動します。\n
     *  `flags` に未定義のビットがある、`token` が NULL なのに `flags` が 0 でない、`pad` が 0 でない場合は、
     *  OS の関数を呼ぶ前に @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  Table: 起動ユーザーの指定ごとの動作と必要な権限
     *
     *  | 指定 | Linux | Windows |
     *  | --- | --- | --- |
     *  | `token` が NULL (ゼロ初期化の既定) | 現在のユーザーで起動します。 | 現在のユーザーで `CreateProcessW` により起動します。 |
     *  | `token` が NULL 以外 | 子プロセスが `setgroups()`、`setresgid()`、`setresuid()` の順に ID を切り替えてから、作業ディレクトリの変更、標準入出力の設定、`execve()` を行います。切り替えに失敗した場合は、プログラムを実行せずに失敗を返します。親は起動時に root、または `CAP_SETUID` と `CAP_SETGID` の両方を持つ必要があります。 | `CreateProcessAsUserW` で起動します。呼び出し元に「プロセス レベル トークンの置き換え」(`SeAssignPrimaryTokenPrivilege`) の特権が必要です。必要な特権がない場合は @ref CPLAT_ERR_PERMISSION_DENIED を返します。 |
     *  | フラグ LOAD_USER_ENVIRONMENT | 環境変数 `HOME`、`USER`、`LOGNAME`、`SHELL` を、トークンのユーザーの値にします。 | `LoadUserProfileW` でプロファイルを読み込み、`CreateEnvironmentBlock` でユーザーの環境変数を作ります。 |
     *
     *  環境変数は、基になる環境 (フラグありはユーザーの環境、なしは親の環境)、@p options の `env_overrides` の順に、
     *  後のものが勝ちます。\n
     *  トークンは、本関数から戻った後も呼び出し側が所有し、@ref cplat_account_token_dispose で破棄します。
     *  同じトークンを複数の起動に使えます。\n
     *  Windows でトークンを指定した起動は、通常の設定では LocalSystem のサービスから使えます。
     *  管理者として実行したプロセスと一般ユーザーのプロセスは、必要な特権を持ちません。
     *  これらのプロセスから起動する場合は、`<cplat/runtime/process_windows.h>` の
     *  `cplat_process_windows_start_with_logon()` に名前とパスワードを指定してください。
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createprocessasuserw
     *  see: https://man7.org/linux/man-pages/man2/setresuid.2.html
     *
     *  @par            Linux のコマンドの探索
     *  `argv[0]` に '/' を含まない場合は、子プロセスの環境 (@p env_overrides を適用した後) の PATH を、
     *  glibc の `execvp` と同じ規則で先頭から探索します。先頭、途中、末尾の空の区間はカレント ディレクトリ
     *  (@p working_directory を指定した場合はそのディレクトリ) です。\n
     *  `execvp` と次の点が異なります。
     *  - PATH は、呼び出し元のプロセスの環境ではなく、子プロセスの環境から取ります。
     *  - PATH がない場合に加え、PATH の値が空文字列の場合も `/bin:/usr/bin` を使います
     *    (`execvp` はカレント ディレクトリを探索します)。
     *  - 実行の形式が不正 (`ENOEXEC`) の場合に、`shell_route` が NEVER であれば `/bin/sh` で実行し直さず、
     *    失敗として報告します。\n
     *  権限のない候補があった場合は、ほかの候補が見つからなくても `EACCES` の失敗として
     *  @ref CPLAT_ERR_PERMISSION_DENIED を返します。
     *  see: https://man7.org/linux/man-pages/man3/exec.3.html
     *
     *  @par            シェルへの回送
     *  `shell_route` に @ref CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE を指定した場合は、
     *  OS が直接実行できないファイルだけをシェル経由で実行します。見つからないコマンドは、シェルへ回しません。
     *  - Linux: `execve()` が `ENOEXEC` で失敗したファイルを、`/bin/sh <パス> <引数>...` で実行します。
     *    `#!` 行のあるスクリプトは、カーネルが直接実行します。
     *  - Windows: `argv[0]` の拡張子が `.bat` または `.cmd` (大文字と小文字を区別しない) のバッチ ファイルを、
     *    システム ディレクトリの `cmd.exe` で `/d /s /c` を指定して実行します。環境変数 `COMSPEC` と `PATH` には
     *    従いません。パスと各引数は、必ず二重引用符で囲んで渡します。\n
     *  Windows でバッチ ファイルのパスまたは引数が、二重引用符、`%`、`!`、`^`、`&`、`|`、`<`、`>`、`(`、`)`、
     *  CR、LF のいずれかを含む場合は、起動せずに @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  `cmd.exe` がこれらの文字を独自に解釈し、引数が別のコマンドとして実行されるおそれがあるためです。
     *  ほかの文字は、二重引用符の中で区切りとして働かないため、そのまま渡します。\n
     *  `shell_route` が NEVER の場合に Windows でバッチ ファイルを指定すると、起動せずに
     *  @ref CPLAT_ERR_UNSUPPORTED を返します。拡張子のない名前には `.exe` だけを補い、バッチ ファイルを探しません。
     *  see: https://blog.rust-lang.org/2024/04/09/cve-2024-24576/
     *
     *  @par            子孫の管理
     *  `termination_scope` に @ref CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS を指定した場合は、子を新しい
     *  プロセス グループ (Linux) またはジョブ オブジェクト (Windows) に入れて起動し、
     *  cplat_process_terminate() でグループまたはジョブの全体を終了させます。\n
     *  次の制約があります。
     *  - Linux で、自分でプロセス グループを抜けた子孫 (`setsid()` や `setpgid()` を呼ぶもの) は終了させられません。
     *  - Windows の終了の依頼 (`CTRL_BREAK_EVENT`) は、親とコンソールを共有するプロセスにだけ届きます。
     *  - 子が別のグループに入るため、端末の Ctrl-C は子へ直接届きません。
     *  - 正常に終了した子が残した子孫は、終了させません。
     *
     *  @par            優先度の指定
     *  @parblock
     *  `priority` に 0 以外を指定すると、子プロセスのプログラムが動き始める前に優先度を設定します。
     *  指定した優先度にする権限がない場合は、プログラムを実行せずに @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  必要な権限とリアルタイムの危険は、`<cplat/runtime/process_priority.h>` を参照してください。
     *
     *  Table: 0 を指定した場合の子プロセスの優先度
     *
     *  | OS | 子プロセスの優先度 |
     *  | --- | --- |
     *  | Linux | 本関数を呼び出したスレッドの優先度を引き継ぎます。リアルタイムも引き継ぎます。 |
     *  | Windows | 「通常」です。親が「アイドル」か「通常以下」の場合は、親と同じです。リアルタイムは引き継ぎません。 |
     *
     *  リアルタイムの親が、通常の優先度の子を起動する場合は、@ref CPLAT_PROCESS_PRIORITY_NORMAL を指定してください。
     *  両 OS で同じ結果になります。\n
     *  子プロセスがさらに起動するプロセスには、OS の引き継ぎの規則が適用されます。\n
     *  Linux では、ユーザーを切り替える前に設定します。切り替えた後は、権限を失うことがあるためです。
     *  see: https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags
     *  @endparblock
     *
     *  @par            出力の取り込み
     *  本関数は @ref CPLAT_PROCESS_STDIO_CALLBACK を受け付けません。非同期の起動で出力を受け取る場合は、
     *  @ref CPLAT_PROCESS_STDIO_NATIVE_HANDLE を使います。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため、自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更しない場合は、同時に実行できます。\n
     *  他スレッドが同時に環境変数を変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_start(const cplat_process_options *options, cplat_process **process_out,
                                                   cplat_process_start_stage *stage_out, cplat_error *detail_out);

    /**
     *  @brief          子プロセスの終了を指定時間内で待機します。
     *  @param[in]      process  対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         終了を検出した場合は @ref CPLAT_OK 、期限切れ時は @ref CPLAT_ERR_TIMEOUT 、
     *                  引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、期限計算の範囲超過時は
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、その他の失敗時は OS の失敗に対応する結果コード
     *                  (@ref CPLAT_ERR_UNKNOWN など) を返します。@ref CPLAT_OK 以外では対象を変えないため、
     *                  もう一度待機できます。
     *
     *  @details        終了と期限切れが同時の場合は @ref CPLAT_OK を返します。Windows では高分解能のタイマーで
     *                  期限を待つため、期限切れは OS の時計の刻みに左右されません。
     *
     *  @details        Linux で @c SIGCHLD が @c SIG_IGN に設定されている場合は、カーネルの自動回収により
     *                  終了待機は @ref CPLAT_OK を返しますが、終了の値を取得できないことがあります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_wait(cplat_process *process, cplat_timespan timeout);

    /**
     *  @brief          子プロセスの終了の値を取得します。
     *  @param[in]      process     対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @param[out]     status_out  終了の値の格納先。NULL を渡してはなりません。
     *                  @ref CPLAT_OK 以外を返す場合は変更しません。
     *  @retval         CPLAT_OK                    終了の値を格納しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  cplat_process_wait() で終了を確かめていない、または引数が不正です。
     *  @retval         CPLAT_ERR_NOT_FOUND         終了した子プロセスがすでに回収されていて、値を取得できませんでした
     *                                              (Linux で @c SIGCHLD が @c SIG_IGN に設定されている場合など)。
     *
     *  通常の終了と異常終了の区別と、OS ごとの値は @ref cplat_process_exit_status を参照してください。\n
     *  cplat_process_terminate() で強制終了した子プロセスの値も、本関数で取得できます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_get_exit_status(cplat_process *process,
                                                             cplat_process_exit_status *status_out);

    /**
     *  @brief          起動した子プロセスの PID (プロセス ID) を取得します。
     *  @param[in]      process  対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @param[out]     pid_out  PID の格納先。NULL を渡してはなりません。
     *  @return         PID を格納した場合は @ref CPLAT_OK を返します。
     *                  引数不正の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *                  ハンドルから PID を取得できない場合は @ref CPLAT_ERR_NOT_FOUND を返し、
     *                  @p pid_out を変更しません。
     *
     *  cplat_process_start() で起動した子プロセスの PID を返します。
     *  子プロセスから受け取った PID との照合など、起動したプロセスを識別する場合に使用します。\n
     *  子プロセスが終了した後も、ハンドルを破棄するまでは起動時の PID を返します。
     *  終了したプロセスの PID は、OS が後続のプロセスへ再び割り当てる場合があります。\n
     *  現在のプロセスの PID は cplat_process_get_pid() で取得します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する破棄操作との同時呼び出しは、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_get_child_pid(cplat_process *process, uint32_t *pid_out);

    /**
     *  @brief          子プロセスを強制終了します。
     *  @param[in]      process  対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @return         結果コードを返します。
     *
     *  @details        Linux では捕捉・無視できない @c SIGKILL を送信し、Windows では
     *                  @c TerminateProcess() を呼び出します。いずれも終了の完了は待機しません。\n
     *                  終了済み、または終わる途中の子プロセスに対しては、@ref CPLAT_OK を返します。\n
     *                  子孫の管理を有効にして起動したプロセスに対しては、Linux ではプロセス グループの全体へ
     *                  @c SIGKILL を送信し、Windows ではジョブの全体を @c TerminateJobObject() で終了させます。
     *
     *  @par            強制終了した子プロセスの終了の値
     *  種別は @ref CPLAT_PROCESS_EXIT_KIND_ABNORMAL です。異常終了の値は、Linux ではシグナル番号の 9、Windows では
     *  `0xE0435054` (`<cplat/runtime/process_windows.h>` の `CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE`) です。\n
     *  強制終了の前に子プロセスが自分で終わっていた場合は、その子プロセスの値です。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_terminate(cplat_process *process);

    /**
     *  @brief          子プロセス ハンドルを破棄します。
     *  @param[in]      process  破棄するプロセス ハンドル。NULL 可。
     *
     *  実行中のプロセスは終了しません。\n
     *  実行中プロセスを終了する場合は、先に cplat_process_terminate() を呼び出してください。\n
     *  Windows で子孫の管理を有効にして起動した場合は、ジョブのハンドルも閉じます。閉じても、ジョブの中のプロセスは
     *  終了しません。\n
     *  ハンドルを閉じる処理が失敗しても、失敗は通知しません。呼び出し側で失敗に対処する手段がないためです。\n
     *  Windows で、@ref CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT を指定して起動した場合は、
     *  読み込んだユーザーのプロファイルを `UnloadUserProfile` で解放します。
     *  子プロセスがプロファイルを使っている間は解放が完了しないことがあるため、子プロセスの終了を待ってから
     *  破棄することを勧めます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する破棄操作および他の操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_process_dispose(cplat_process *process);

    /**
     *  @brief          子プロセスを起動し、指定時間内に終了を待機して終了の値を取得します。
     *  @param[in]      options        起動オプション。NULL を渡してはなりません。
     *  @param[in]      timeout        0 以上の有限待機時間、または無期限。
     *  @param[out]     status_out     終了の値の格納先。NULL を渡してはなりません。@ref CPLAT_OK 以外を返す場合は、
     *                  種別が @ref CPLAT_PROCESS_EXIT_KIND_NONE 、終了コードが `EXIT_FAILURE`、異常終了の値が 0 です。
     *  @param[out]     stage_out      起動に失敗した段階の格納先。NULL 可。起動した後の失敗と成功では
     *                  @ref CPLAT_PROCESS_START_STAGE_NONE を格納します。
     *  @param[out]     detail_out     エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時および OS の関数の失敗以外の結果では空の値を格納します。
     *  @return         子プロセスの終了を確かめた場合は、異常終了を含めて、終了の値を格納して @ref CPLAT_OK を返します。
     *                  期限切れ時は @ref CPLAT_ERR_TIMEOUT を返します。
     *                  Linux で @c SIGCHLD が @c SIG_IGN に設定されていて、終了の値を取得できない場合は、
     *                  @ref CPLAT_ERR_NOT_FOUND を返します。
     *                  子孫の管理を有効にした実行で、終了要求コールバックを登録していない親が終了要求を受けた後に
     *                  呼び出した場合は、起動せずに @ref CPLAT_ERR_CANCELED を返します。
     *                  子孫の管理を有効にした実行を Linux で `exec` しない `fork()` の子から呼び出した場合は、
     *                  子プロセスを起動せずに @ref CPLAT_ERR_UNSUPPORTED を返します。
     *                  範囲外の期限、引数不正、Windows の不正な UTF-8 入力には対応する結果コードを返します。
     *                  プログラムを起動できなかった場合は、cplat_process_start() と同じ結果コードを返します。
     *                  OS の待機に失敗した場合は、子プロセスを強制終了し、OS の失敗に対応する結果コードを返します。
     *
     *  @details        待機が期限切れとなった場合は子プロセスを強制終了し、終了回収を試みてから
     *                  @ref CPLAT_ERR_TIMEOUT を返します。Linux の PATH 探索は @ref cplat_process_start() に準じます。\n
     *                  @p options の `identity` による起動ユーザーの指定、シェルへの回送も、
     *                  @ref cplat_process_start() と同じです。\n
     *                  戻り値が失敗で段階が @ref CPLAT_PROCESS_START_STAGE_NONE の場合は、子プロセスを
     *                  起動した後の失敗です。@ref CPLAT_ERR_CANCELED と、`fork()` の子から呼び出した場合の
     *                  @ref CPLAT_ERR_UNSUPPORTED の段階は、@ref CPLAT_PROCESS_START_STAGE_PREPARE です。\n
     *                  Linux では、プログラムの実行が始まるまでの時間を、期限で打ち切れません。
     *
     *  @par            子孫の管理と段階的な終了
     *  `termination_scope` が DESCENDANTS の場合は、期限切れで次の順に処理します。
     *  1. `termination_grace_period` が 0 より大きい場合は、終了を依頼します。Linux はグループへ @c SIGTERM を送り、
     *     Windows はグループへ @c CTRL_BREAK_EVENT を送ります。
     *  2. 直接の子の終了を、猶予時間を上限に待ちます。
     *  3. グループまたはジョブの全体を強制終了します。直接の子が猶予の間に終了した場合も行います。
     *  4. 直接の子の回収を、@ref CPLAT_PROCESS_TERMINATE_WAIT_MS を上限に待ちます。\n
     *  関数が戻った時点で、子孫が終了の途中である場合があります。待つのは直接の子の回収だけです。
     *
     *  @par            終了要求の中継
     *  子孫の管理を有効にした実行の待機中に親が終了要求 (Linux の @c SIGINT と @c SIGTERM 、Windows の
     *  コンソール制御イベント) を受けると、期限切れと同じ手順を直ちに始め、子の終わり方に応じた値を
     *  @p status_out へ格納して @ref CPLAT_OK を返します。強制終了した場合の値は、cplat_process_terminate() と同じです。
     *  終了の依頼だけで終わった場合の異常終了の値は、Linux ではシグナル番号の 15、Windows では `0xC000013A` です。
     *  子が依頼を処理して自分で終わった場合は、子が返した終了コードです。\n
     *  初めて呼んだ時点で、終了処理のシグナル ハンドラーを設置します。@c system() と異なり、待機中にシグナルの
     *  設定は変更しません。ハンドラーの設置の条件、独自のハンドラーとの関係、終了要求コールバックを登録していない
     *  親の終了の保留は、`app/cplat/docs/prerequisites.md` (cplat の前提) を参照してください。
     *
     *  @par            出力の取り込み
     *  `stdout_spec` または `stderr_spec` の `mode` に @ref CPLAT_PROCESS_STDIO_CALLBACK を指定すると、子の出力を
     *  `output_fn` へ実行中に順次渡します。`data` は子が書き込んだバイト列を変換せずに渡し、cplat はため込みません。
     *  `stdin_spec` に CALLBACK を指定した場合と、`output_fn` が NULL の場合は @ref CPLAT_ERR_INVALID_ARGUMENT です。\n
     *  直接の子が終了した後は、パイプに残った出力を読み切ってから戻ります。子孫がパイプを開いたまま残る場合に
     *  備え、読み切りは @ref CPLAT_PROCESS_TERMINATE_WAIT_MS を上限とします。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_run_sync(const cplat_process_options *options, cplat_timespan timeout,
                                                      cplat_process_exit_status *status_out,
                                                      cplat_process_start_stage *stage_out, cplat_error *detail_out);

    /**
     *  @brief          1 本のコマンド文字列をシェルで実行し、指定時間内に終了を待機して終了の値を取得します。
     *  @param[in]      command        シェルへ渡すコマンド文字列 (UTF-8)。NULL と空文字列を渡してはなりません。
     *  @param[in]      options        起動オプション。NULL 可 (ゼロ初期化と同じ)。`argv` は NULL でなければなりません。
     *  @param[in]      timeout        0 以上の有限待機時間、または無期限。
     *  @param[out]     status_out     終了の値の格納先。NULL を渡してはなりません。@ref CPLAT_OK 以外を返す場合は、
     *                  種別が @ref CPLAT_PROCESS_EXIT_KIND_NONE 、終了コードが `EXIT_FAILURE`、異常終了の値が 0 です。
     *  @param[out]     stage_out      起動に失敗した段階の格納先。NULL 可。cplat_process_run_sync() と同じです。
     *  @param[out]     detail_out     エラー詳細の格納先。NULL 可。cplat_process_run_sync() と同じです。
     *  @return         戻り値は cplat_process_run_sync() と同じです。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p command が NULL または空文字列、`options->argv` が NULL でない、
     *                                              またはほかの引数が不正です。
     *  @retval         CPLAT_ERR_CANCELED          終了要求コールバックを登録していない親が終了要求を受けた後に
     *                                              呼び出しました。子プロセスを起動していません。
     *  @retval         CPLAT_ERR_UNSUPPORTED       Linux で `exec` しない `fork()` の子から呼び出しました。
     *                                              子プロセスを起動していません。
     *
     *  @details        @p command を解析せず、常にシェルへ渡します。\n
     *                  Linux では `/bin/sh -c <command>` を起動します。Windows では、システム ディレクトリの
     *                  `cmd.exe` を `/d /s /c "<command>"` で起動します。@p command は引用も変換もせず、全体を
     *                  二重引用符で 1 回だけ囲みます。環境変数 `COMSPEC` と `PATH` には従いません。\n
     *                  `termination_scope` の指定に関係なく、子孫まで終了させます。`shell_route` は参照しません。
     *                  期限切れ、終了要求の中継、出力の取り込みは、子孫の管理を有効にした
     *                  cplat_process_run_sync() と同じです。\n
     *                  @p command の中のコマンドが見つからない場合は、シェルを起動できているため
     *                  @ref CPLAT_OK を返します。終了コードは、シェルが決めた値 (Linux では 127) です。\n
     *                  @p status_out に格納するのは、シェルの終わり方です。中のコマンドがシグナルで終了し、シェルが
     *                  128 以上の終了コードを返した場合は、@ref CPLAT_PROCESS_EXIT_KIND_EXITED です。不正なメモリの
     *                  参照なら、終了コードは 139 です。シェルが、最後のコマンドの実行に自分自身を置き換えた場合は、
     *                  コマンドのシグナルが @ref CPLAT_PROCESS_EXIT_KIND_ABNORMAL になります。
     *                  コマンドの異常終了を確実に見分ける場合は、cplat_process_run_sync() でコマンドを直接起動して
     *                  ください。\n
     *                  @c system() と異なり、待機中にシグナルの設定は変更しません。シグナル ハンドラーの設置は
     *                  `app/cplat/docs/prerequisites.md` (cplat の前提) を参照してください。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_run_shell_sync(const char *command, const cplat_process_options *options,
                                                            cplat_timespan timeout,
                                                            cplat_process_exit_status *status_out,
                                                            cplat_process_start_stage *stage_out,
                                                            cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_PROCESS_H */
