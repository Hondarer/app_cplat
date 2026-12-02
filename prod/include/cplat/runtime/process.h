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
#include <cplat/account/account_token.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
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

/** @brief cplat_process_run_sync() が期限切れによる強制終了の後に終了を待つ上限 [ms]。 */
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

    /** @brief 子プロセスを動かすユーザーの指定方法。 */
    typedef enum cplat_process_identity_kind
    {
        CPLAT_PROCESS_IDENTITY_CURRENT = 0,   /**< 現在のユーザー (既定)。 */
        CPLAT_PROCESS_IDENTITY_TOKEN = 1,     /**< token で指定したユーザー。 */
        CPLAT_PROCESS_IDENTITY_CREDENTIAL = 2 /**< name と password で指定したユーザー。 */
    } cplat_process_identity_kind;

/** @brief 起動先のユーザーのプロファイルと環境変数を用意する。 */
#define CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT 0x00000001U

    /**
     *  @brief          子プロセスを動かすユーザーの指定です。ゼロ初期化は現在のユーザーを表します。
     *
     *  `kind` ごとに使う項目は次のとおりです。使わない項目は 0 または NULL にしてください。
     *
     *  Table: 指定方法ごとに使う項目
     *
     *  | kind | flags | token | name | password |
     *  | --- | --- | --- | --- | --- |
     *  | @ref CPLAT_PROCESS_IDENTITY_CURRENT | 0 | NULL | NULL | NULL |
     *  | @ref CPLAT_PROCESS_IDENTITY_TOKEN | 任意 | 必須 | NULL | NULL |
     *  | @ref CPLAT_PROCESS_IDENTITY_CREDENTIAL | 任意 | NULL | 必須 (空文字列は不可) | 必須 (空文字列は可) |
     */
    typedef struct cplat_process_identity
    {
        cplat_process_identity_kind kind; /**< 指定方法。 */
        unsigned int flags;               /**< CPLAT_PROCESS_IDENTITY_FLAG_* の論理和。 */
        const cplat_account_token *token; /**< TOKEN の場合のトークン。所有権は移動しません。 */
        const char *name;                 /**< CREDENTIAL の場合のユーザー名 (UTF-8)。 */
        const char *password;             /**< CREDENTIAL の場合のパスワード (UTF-8)。 */
    } cplat_process_identity;

    /** @brief 子プロセス起動オプション。 */
    typedef struct cplat_process_options
    {
        char *const *argv;               /**< コマンドと引数の配列 (NULL 終端)。NULL を渡してはなりません。 */
        char *const *env_overrides;      /**< 追加・上書きする KEY=VALUE 配列 (NULL 終端)。NULL 可。 */
        const char *working_directory;   /**< 作業ディレクトリ。NULL の場合は親の作業ディレクトリを継承します。 */
        cplat_process_stdio stdin_spec;  /**< stdin 指定。 */
        cplat_process_stdio stdout_spec; /**< stdout 指定。 */
        cplat_process_stdio stderr_spec; /**< stderr 指定。 */
        cplat_process_identity identity; /**< 子プロセスを動かすユーザーの指定。ゼロ初期化は現在のユーザーです。 */
    } cplat_process_options;

    typedef struct cplat_process cplat_process; /**< 子プロセス ハンドル。 */

    /**
     *  @brief          子プロセスを起動します。
     *  @param[in]      options      起動オプション。NULL を渡してはなりません。
     *  @param[out]     process_out  起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *  @retval         CPLAT_OK                    子プロセスを起動しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  引数または @p options の `identity` が不正です。
     *  @retval         CPLAT_ERR_UNSUPPORTED       Linux で、CREDENTIAL を指定しました。
     *  @retval         CPLAT_ERR_LIMIT_EXCEEDED    Windows で、`CreateProcessWithTokenW` または
     *                                              `CreateProcessWithLogonW` に渡すコマンド ラインが
     *                                              1024 文字を超えています。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED Windows で、CREDENTIAL の資格情報が誤っています
     *                                              (`ERROR_LOGON_FAILURE`)。
     *  @return         上記以外の失敗時は、結果コードを返します。
     *
     *  Windows では @p options 内の引数、環境変数上書き、作業ディレクトリを UTF-16 へ厳密に変換します。
     *  UTF-8 として不正な入力は置換せず @ref CPLAT_ERR_INVALID_ENCODING を返します。
     *
     *  @par            起動ユーザーの指定
     *  `options->identity` で、子プロセスを動かすユーザーを指定します。ゼロ初期化の指定は、現在のユーザーで起動します。\n
     *  `kind` が未定義、`flags` に未定義のビットがある、TOKEN で `token` が NULL、CREDENTIAL で `name` が
     *  NULL または空、`password` が NULL、指定方法に対応しない項目が 0 または NULL でない場合は、
     *  OS の関数を呼ぶ前に @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  Table: 起動ユーザーの指定ごとの動作と必要な権限
     *
     *  | 指定 | Linux | Windows |
     *  | --- | --- | --- |
     *  | CURRENT | 現在のユーザーで起動します。 | 現在のユーザーで `CreateProcessW` により起動します。 |
     *  | TOKEN | 子プロセスが `setgroups()`、`setresgid()`、`setresuid()` の順に ID を切り替えてから、作業ディレクトリの変更、標準入出力の設定、`execve()` を行います。切り替えに失敗した子プロセスは、標準エラー出力へ errno を含む診断を書き、終了コード 127 で終了します。親は root、または `CAP_SETUID` と `CAP_SETGID` を持つ必要があります。 | `CreateProcessAsUserW` で起動します。`ERROR_PRIVILEGE_NOT_HELD` で失敗した場合だけ、`CreateProcessWithTokenW` で起動し直します。後者は、呼び出し元のセッションで起動します。 |
     *  | CREDENTIAL | @ref CPLAT_ERR_UNSUPPORTED を返します。 | `CreateProcessWithLogonW` で起動します。LocalSystem からは使えません (OS のエラーを結果コードへ変換して返します)。`ERROR_LOGON_FAILURE` は @ref CPLAT_ERR_PERMISSION_DENIED です。 |
     *  | フラグ LOAD_USER_ENVIRONMENT (TOKEN) | 環境変数 `HOME`、`USER`、`LOGNAME`、`SHELL` を、トークンのユーザーの値にします。 | `LoadUserProfileW` でプロファイルを読み込み、`CreateEnvironmentBlock` でユーザーの環境変数を作ります。`CreateProcessWithTokenW` へ切り替えた場合は、`LOGON_WITH_PROFILE` を指定します。 |
     *  | フラグ LOAD_USER_ENVIRONMENT (CREDENTIAL) | (対象外) | `LOGON_WITH_PROFILE` を指定します。 |
     *
     *  環境変数は、基になる環境 (フラグありはユーザーの環境、なしは親の環境)、@p options の `env_overrides` の順に、
     *  後のものが勝ちます。\n
     *  トークンは、本関数から戻った後も呼び出し側が所有し、破棄します。同じトークンを複数の起動に使えます。\n
     *  Windows の `CreateProcessWithTokenW` と `CreateProcessWithLogonW` は、継承するハンドルの一覧を受け取らず、
     *  コマンド ラインが 1024 文字までです。これらを呼ぶ前に、組み立てたコマンド ラインが 1024 文字
     *  (終端を除く) を超える場合は @ref CPLAT_ERR_LIMIT_EXCEEDED を返します。
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithtokenw
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw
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
     *  @brief          子プロセスの終了を指定時間内で待機します。
     *  @param[in]      process  対象のプロセス ハンドル。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         終了を検出した場合は @ref CPLAT_OK 、期限切れ時は @ref CPLAT_ERR_TIMEOUT 、
     *                  引数不正時は @ref CPLAT_ERR_INVALID_ARGUMENT 、期限計算の範囲超過時は
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、その他の失敗時は @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @details        Linux で @c SIGCHLD が @c SIG_IGN に設定されている場合は、カーネルの自動回収により
     *                  終了待機は @ref CPLAT_OK を返しますが、終了コードを取得できないことがあります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p process に対する操作は同時に実行できます。\n
     *  同一 @p process に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_wait(cplat_process *process, cplat_timespan timeout);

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
     *  ハンドルを閉じる処理が失敗しても、失敗は通知しません。呼び出し側に、失敗を受けて取れる手段がないためです。\n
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
     *  @brief          子プロセスを起動し、指定時間内に終了を待機して終了コードを取得します。
     *  @param[in]      options        起動オプション。NULL を渡してはなりません。
     *  @param[in]      timeout        0 以上の有限待機時間、または無期限。
     *  @param[out]     exit_code_out  終了コードの格納先。NULL を渡してはなりません。
     *  @return         正常終了時は終了コードを格納して @ref CPLAT_OK 、期限切れ時は @ref CPLAT_ERR_TIMEOUT を返します。
     *                  範囲外の期限、引数不正、Windows の不正な UTF-8 入力には対応する結果コードを返します。
     *
     *  @details        待機が期限切れとなった場合は子プロセスを強制終了し、終了回収を試みてから
     *                  @ref CPLAT_ERR_TIMEOUT を返します。Linux の PATH 探索は @ref cplat_process_start() に準じます。\n
     *                  @p options の `identity` による起動ユーザーの指定も、@ref cplat_process_start() と同じです。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  Linux 環境では、子プロセスへ引き継ぐため自プロセスの環境変数を読み取ります。\n
     *  他スレッドが環境変数を同時に変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_run_sync(const cplat_process_options *options, cplat_timespan timeout,
                                                      int *exit_code_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_PROCESS_H */
