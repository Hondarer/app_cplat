/**
 *******************************************************************************
 *  @file           process_windows.h
 *  @brief          Windows 専用の、名前とパスワードを指定した子プロセス起動 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/20
 *  @version        1.0.0
 *
 *  Windows 専用の API です。呼び出し元は `#if defined(PLATFORM_WINDOWS)` の中でのみ使用してください。\n
 *  `CreateProcessWithLogonW()` を使い、トークンを事前に取得せずに、一般ユーザーのプロセスから
 *  名前とパスワードを指定して子プロセスを起動します。
 *
 *  @par            制限事項
 *  - 同期の実行に相当する関数と、コマンド文字列をシェルに渡す入口は設けません。
 *    終了を待つ場合は、返したハンドルを @ref cplat_process_wait と @ref cplat_process_get_exit_status に渡します。
 *  - 継承するハンドルの一覧は渡せません。
 *  - コマンド ラインの上限は、`cmd.exe` 経由の場合も含めて組み立てた後の長さで、終端を除いて 1024 文字です。
 *  - LocalSystem からはこの起動方法を使えません。
 *  - 子孫までの終了 (@ref CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS) とは組み合わせられません。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_RUNTIME_PROCESS_WINDOWS_H
#define CPLAT_RUNTIME_PROCESS_WINDOWS_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/error.h>
    #include <cplat/cplat_export.h>
    #include <cplat/runtime/process.h>

/**
 *  @ingroup        CPLAT_RUNTIME
 *  @{
 */

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

/**
 *  @brief          cplat が子プロセスを強制終了するときに、OS へ渡す終了の値です。
 *
 *  cplat_process_terminate()、期限切れ、終了の依頼の猶予の後の強制終了と、子孫をまとめた強制終了で使います。\n
 *  @ref cplat_process_exit_status では、種別が @ref CPLAT_PROCESS_EXIT_KIND_ABNORMAL になり、`abnormal_code` が
 *  この値になります。\n
 *  タスク マネージャーや監視の道具など、cplat 以外からも見える値です。符号付きの整数では -532459436 です。\n
 *  負の値のため、バッチ ファイルでは `if errorlevel 1` ではなく `if not %errorlevel%==0` で失敗を判定してください。\n
 *  マイクロソフト以外が決めた値であることを示すビットが 1 で、OS が予約しているビット 28 が 0 の値です。
 *  see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-erref/87fba13e-bf06-450e-83b1-9241dc81e781
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raiseexception
 */
#define CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE 0xE0435054U

/** @brief 起動先のユーザーのプロファイルを読み込み、そのユーザーの環境変数で起動する。 */
#define CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE 0x00000001U

    /**
     *  @brief          名前とパスワードで子プロセスを起動するオプションです。
     *
     *  `name` と `password` は UTF-8 の文字列で、どちらも NULL は指定できません。\n
     *  `name` は `ドメイン\名前`、`名前@ドメイン` (UPN)、`名前` のいずれかで、空文字列は指定できません。\n
     *  `password` には空文字列も指定できます。\n
     *  `flags` は 0 または @ref CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE です。\n
     *  `pad` は明示的なパディングで、常に 0 を指定します。\n
     *  `process` は、@ref cplat_process_options の `identity` 全体をゼロ初期化し、
     *  `termination_scope` に @ref CPLAT_PROCESS_TERMINATION_SCOPE_CHILD を指定します。\n
     *  構造体の大きさは版により変わるため、利用側は cplat の版に合わせて再コンパイルします。
     */
    typedef struct cplat_process_windows_logon_options
    {
        const char *name;              /**< アカウントの名前 (UTF-8)。NULL および空文字は不可。 */
        const char *password;          /**< パスワード (UTF-8)。NULL は不可。空文字は可。 */
        unsigned int flags;            /**< CPLAT_PROCESS_WINDOWS_LOGON_FLAG_* の論理和。 */
        unsigned int pad;              /**< 明示的なパディング。常に 0 を指定する。 */
        cplat_process_options process; /**< 共通の起動オプション。identity 全体はゼロのままにする。 */
    } cplat_process_windows_logon_options;

    /**
     *  @brief          名前とパスワードを指定して子プロセスを起動します。
     *  @param[in]      options     起動オプション。NULL を渡してはなりません。
     *  @param[out]     process_out 起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *  @param[out]     stage_out   失敗した段階の格納先。NULL 可。成功した場合は
     *                  @ref CPLAT_PROCESS_START_STAGE_NONE を格納します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時および OS の関数の失敗以外の結果では空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_LIMIT_EXCEEDED 、@ref CPLAT_ERR_NOT_FOUND 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  @ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  その他の OS の失敗に対応する結果コードのいずれかを返します。
     *
     *  @p options または @p process_out が NULL、`options->name` が NULL または空、`options->password` が NULL、
     *  `options->flags` に未定義のビットがある、`options->pad` が 0 でない、`options->process.identity` 全体が
     *  ゼロでない場合は、OS の関数を呼ばずに @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  `options->name` が `ドメイン\名前` の形でドメイン名またはユーザー名が空の場合も
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  `options->process` の `argv`、環境変数の上書き、作業ディレクトリ、標準入出力、シェルへの回送、
     *  終了の猶予時間、優先度は @ref cplat_process_start と同じ規則で検査します。
     *  標準入出力のコールバック指定と、0 より大きい終了の猶予時間は @ref CPLAT_ERR_INVALID_ARGUMENT です。\n
     *  `options->process.termination_scope` に @ref CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS を指定した場合は、
     *  起動せずに @ref CPLAT_ERR_UNSUPPORTED を返します。\n
     *  `options->process.shell_route` が @ref CPLAT_PROCESS_SHELL_ROUTE_NEVER のままバッチ ファイルを指定すると
     *  @ref CPLAT_ERR_UNSUPPORTED を返します。@ref CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE の場合だけ
     *  システム ディレクトリの `cmd.exe` 経由で起動し、拒否する文字を含む引数は @ref CPLAT_ERR_INVALID_ARGUMENT
     *  です。\n
     *  組み立てたコマンド ラインが、`cmd.exe` 経由の場合も含めて終端を除き 1024 文字を超える場合は
     *  @ref CPLAT_ERR_LIMIT_EXCEEDED を返します。\n
     *  `flags` に @ref CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE を指定した場合は、`CreateProcessWithLogonW()`
     *  に `LOGON_WITH_PROFILE` を渡します。0 の場合は 0 を渡します。\n
     *  `ERROR_LOGON_FAILURE` は @ref CPLAT_ERR_PERMISSION_DENIED と Windows のエラー詳細を返します。
     *  ログオンの失敗の段階は @ref CPLAT_PROCESS_START_STAGE_IDENTITY です。ほかの段階と結果コードは
     *  @ref cplat_process_start と同じです。\n
     *  UTF-16 へ変換したパスワードは、成功と失敗のいずれでも解放前に `cplat_secure_zero()` で消去します。\n
     *  OS の関数の失敗時は @p detail_out とスレッド ローカルの直前値へ同じ詳細を記録し、
     *  成功時および OS の関数の失敗以外の結果では両方をクリアします。
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-createprocesswithlogonw
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  他スレッドが環境変数を同時に変更する場合は、呼び出し側で同期してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_windows_start_with_logon(
        const cplat_process_windows_logon_options *options, cplat_process **process_out,
        cplat_process_start_stage *stage_out, cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

/** @} */

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_RUNTIME_PROCESS_WINDOWS_H */
