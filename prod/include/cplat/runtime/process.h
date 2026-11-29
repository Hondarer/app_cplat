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

#include <stddef.h>
#include <stdint.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/base/wait.h>
#include <cplat/cplat_export.h>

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

/** @brief cplat_process_timed_run_sync() が期限切れによる強制終了の後に終了を待つ上限 [ms]。 */
#define CPLAT_PROCESS_TERMINATE_WAIT_MS 3000

    /** @brief 子プロセスの標準入出力ハンドルの扱い。 */
    typedef enum cplat_process_stdio_mode
    {
        CPLAT_PROCESS_STDIO_INHERIT = 0,      /**< 親プロセスの標準ハンドルを継承します。 */
        CPLAT_PROCESS_STDIO_NULL_DEVICE = 1,  /**< null device へ接続します。 */
        CPLAT_PROCESS_STDIO_NATIVE_HANDLE = 2 /**< native_handle で指定した OS ハンドルを使います。 */
    } cplat_process_stdio_mode;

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

    /** @brief 子プロセス起動オプション。 */
    typedef struct cplat_process_options
    {
        char *const *argv;               /**< コマンドと引数の配列 (NULL 終端)。NULL を渡してはなりません。 */
        char *const *env_overrides;      /**< 追加・上書きする KEY=VALUE 配列 (NULL 終端)。NULL 可。 */
        const char *working_directory;   /**< 作業ディレクトリ。NULL の場合は親の作業ディレクトリを継承します。 */
        cplat_process_stdio stdin_spec;  /**< stdin 指定。 */
        cplat_process_stdio stdout_spec; /**< stdout 指定。 */
        cplat_process_stdio stderr_spec; /**< stderr 指定。 */
    } cplat_process_options;

    typedef struct cplat_process cplat_process; /**< 子プロセス ハンドル。 */

    /**
     *  @brief          子プロセスを起動します。
     *  @param[in]      options      起動オプション。NULL を渡してはなりません。
     *  @param[out]     process_out  起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *  @return         結果コードを返します。
     *
     *  Windows では @p options 内の引数、環境変数上書き、作業ディレクトリを UTF-16 へ厳密に変換します。
     *  UTF-8 として不正な入力は置換せず @ref CPLAT_ERR_INVALID_ENCODING を返します。
     *
     *  @par            Linux のコマンドの探索
     *  `argv[0]` に '/' を含まない場合は、子プロセスの環境 (@p env_overrides を適用した後) の PATH を、
     *  glibc の `execvp` と同じ規則で先頭から探索します。先頭、途中、末尾の空の区間はカレント ディレクトリ
     *  (@p working_directory を指定した場合はそのディレクトリ) です。\n
     *  `execvp` と次の点が異なります。
     *  - PATH は、呼び出し元のプロセスの環境ではなく、子プロセスの環境から取ります。
     *  - PATH がない場合に加え、PATH の値が空文字列の場合も `/bin:/usr/bin` を使います
     *    (`execvp` はカレント ディレクトリを探索します)。
     *  - 実行の形式が不正 (`ENOEXEC`) の場合に、`/bin/sh` で実行し直さず、失敗として報告します。\n
     *  起動に失敗した子プロセスは、errno を含む診断を標準エラー出力へ書き、終了コード 127 で終了します。
     *  権限のない候補があった場合は、ほかの候補が見つからなくても `EACCES` を報告します。
     *  see: https://man7.org/linux/man-pages/man3/exec.3.html
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため、自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更しない場合は、同時に実行できます。\n
     *  他スレッドが同時に環境変数を変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_start(const cplat_process_options *options, cplat_process **process_out);

    /**
     *  @brief          子プロセスの終了を無期限に待機します。
     *  @param[in]      process  対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @return         終了を検出した場合 (終了した子プロセスがすでに回収されていた場合を含む) は
     *                  @ref CPLAT_OK を返します。
     *                  @p process が NULL の場合は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  その他の失敗時は @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @details        Linux で @c SIGCHLD が @c SIG_IGN に設定されている場合は、
     *                  カーネルによる自動回収により終了待機は @ref CPLAT_OK を返しますが、
     *                  終了コードを取得できないことがあります (@ref cplat_process_get_exit_code() 参照)。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_wait(cplat_process *process);

    /**
     *  @brief          子プロセスの終了を指定期限内で待機します。
     *  @param[in]      process     対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @param[in]      timeout_ms  タイムアウト [ms]。@ref CPLAT_WAIT_FOREVER または
     *                              @ref CPLAT_NO_WAIT も指定可能です。
     *                              負値を渡した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  @return         終了を検出した場合 (終了した子プロセスがすでに回収されていた場合を含む) は
     *                  @ref CPLAT_OK 、期限切れ時は @ref CPLAT_ERR_TIMEOUT 、
     *                  引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  その他の失敗時は @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @details        Linux で @c SIGCHLD が @c SIG_IGN に設定されている場合は、
     *                  カーネルによる自動回収により終了待機は @ref CPLAT_OK を返しますが、
     *                  終了コードを取得できないことがあります (@ref cplat_process_get_exit_code() 参照)。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_timed_wait(cplat_process *process, int timeout_ms);

    /**
     *  @brief          子プロセスの終了コードを取得します。
     *  @param[in]      process        対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @param[out]     exit_code_out  終了コードの格納先。NULL を渡してはなりません。
     *  @return         終了コードを格納した場合は @ref CPLAT_OK を返します。
     *                  終了した子プロセスがすでに回収されていて終了コードを取得できなかった場合
     *                  (Linux で @c SIGCHLD が @c SIG_IGN に設定されている場合など) は
     *                  @ref CPLAT_ERR_NOT_FOUND を返し、@p exit_code_out を変更しません。
     *                  未終了または引数不正の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_get_exit_code(cplat_process *process, int *exit_code_out);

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
     *                  @c TerminateProcess() を呼び出します。いずれも終了の完了は待機しません。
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
     *  ハンドルを閉じる処理が失敗しても、失敗は通知しません。呼び出し側に、失敗を受けて取れる手段がないためです。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する破棄操作および他の操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_process_dispose(cplat_process *process);

    /**
     *  @brief          子プロセスを起動し、終了まで無期限に待機して終了コードを取得します。
     *  @param[in]      options        起動オプション。NULL を渡してはなりません。
     *  @param[out]     exit_code_out  終了コードの格納先。NULL を渡してはなりません。
     *  @return         結果コードを返します。
     *
     *  @details        @ref cplat_process_timed_run_sync() に @ref CPLAT_WAIT_FOREVER を渡した場合と
     *                  同じ動作です。Linux での PATH 探索規則は @ref cplat_process_start() に準じます。
     *                  Windows では起動オプションの UTF-8 文字列を厳密に変換し、不正な入力は
     *                  @ref CPLAT_ERR_INVALID_ENCODING を返します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため、自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更しない場合は、同時に実行できます。\n
     *  他スレッドが同時に環境変数を変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_run_sync(const cplat_process_options *options, int *exit_code_out);

    /**
     *  @brief          子プロセスを起動し、指定期限内で終了を待機して終了コードを取得します。
     *  @param[in]      options        起動オプション。NULL を渡してはなりません。
     *  @param[in]      timeout_ms     タイムアウト [ms]。@ref CPLAT_WAIT_FOREVER または
     *                                 @ref CPLAT_NO_WAIT も指定可能です。
     *                                 負値を渡した場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *  @param[out]     exit_code_out  終了コードの格納先。NULL を渡してはなりません。
     *  @return         正常終了時は終了コードを格納して @ref CPLAT_OK 、
     *                  期限切れ時は @ref CPLAT_ERR_TIMEOUT を返します。
     *                  Windows では起動オプションの UTF-8 文字列が不正な場合、
     *                  @ref CPLAT_ERR_INVALID_ENCODING を返します。
     *
     *  @details        待機が期限切れとなった場合は @ref cplat_process_terminate() で強制終了し、
     *                  @ref CPLAT_PROCESS_TERMINATE_WAIT_MS を上限として終了を待ってから
     *                  @ref CPLAT_ERR_TIMEOUT を返します (@p exit_code_out は @c EXIT_FAILURE のまま)。\n
     *                  Linux での PATH 探索規則は @ref cplat_process_start() に準じます。\n
     *                  Linux の割り込み不可の待ち (@c ps の @c D 状態) にあるプロセスや、
     *                  Windows で実行中の I/O が完了または取り消されていないプロセスは、
     *                  強制終了を行っても上限内に終了しない場合があります。\n
     *                  上限内に終了しなかった場合、Linux では子プロセスが終了した後、
     *                  親プロセスが終わるまでゾンビ プロセスとして残ります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため、自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更しない場合は、同時に実行できます。\n
     *  他スレッドが同時に環境変数を変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_timed_run_sync(const cplat_process_options *options, int timeout_ms,
                                                            int *exit_code_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_PROCESS_H */
