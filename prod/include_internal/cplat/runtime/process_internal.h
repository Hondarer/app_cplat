/**
 *******************************************************************************
 *  @file           process_internal.h
 *  @brief          プロセス起動ユーティリティの内部インターフェイスを共有します。
 *  @author         Tetsuo Honda
 *  @date           2026/06/20
 *
 *  process.c が公開する、ライブラリ内部向けの拡張関数を宣言します。
 *  このヘッダーはモジュール内部でのみ使用します。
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

#ifndef CPLAT_RUNTIME_PROCESS_INTERNAL_H
#define CPLAT_RUNTIME_PROCESS_INTERNAL_H

#include <stdint.h>
#include <stdlib.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/runtime/process.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          既存の OS プロセス ハンドルを cplat_process でラップします。
     *  @param[in]      native_handle  ラップする OS ネイティブ ハンドル。
     *                                 Linux ではプロセス ID (pid_t)、Windows では HANDLE。
     *  @return         成功時はプロセス ハンドル、失敗時は NULL を返します。
     *
     *  自前で子プロセスを起動せず外部で得たプロセス ハンドル (例: ShellExecuteExW の
     *  hProcess) を、cplat_process_wait() などの共通 API で扱えるようにします。\n
     *  返したハンドルの所有権は呼び出し側へ移り、cplat_process_dispose() で解放します。
     *  Windows では destroy 時に CloseHandle() が呼び出されます。\n
     *  本関数はプロセス起動ユーティリティ内部の拡張であり、昇格などの上位コンポーネント
     *  から共通の待機・終了の値の取得・破棄を再利用するために用います。
     */
    cplat_process *cplat_internal_process_adopt_native(intptr_t native_handle);

    /**
     *  @brief          終了の値に、終了していない、または取得していないことを表す値を設定します。
     *  @param[out]     status_out  終了の値の格納先。NULL を渡してはなりません。
     *
     *  種別は @ref CPLAT_PROCESS_EXIT_KIND_NONE 、終了コードは `EXIT_FAILURE`、異常終了の値は 0 です。
     *  終了コードだけを調べる利用者が、失敗を成功と誤らないようにするため、終了コードを 0 にしません。\n
     *  実体を持つ翻訳単位を増やさないよう、static inline 関数として提供します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    static inline void cplat_internal_process_exit_status_set_none(cplat_process_exit_status *status_out)
    {
        status_out->kind = CPLAT_PROCESS_EXIT_KIND_NONE;
        status_out->exit_code = EXIT_FAILURE;
        status_out->abnormal_code = 0U;
    }

    /** @brief 子プロセスの起動の内部指定です。ゼロ初期化は、現在のユーザーでの起動を表します。 */
    typedef struct cplat_internal_process_launch
    {
        const cplat_account_token *token; /**< 起動先のユーザーのトークン。NULL は現在のユーザー。 */
        int load_user_environment;        /**< 0 以外: 起動先のユーザーのプロファイルと環境変数を用意する。 */
        int unused;                       /**< 8 [byte] アラインメント用の明示パディングです。値は参照しません。 */
        const char *desktop;              /**< Windows: STARTUPINFO の lpDesktop (UTF-8)。NULL は指定しない。 */
        char *const *session_env;         /**< Linux: 加える環境変数 (KEY=VALUE、NULL 終端)。NULL 可。 */
    } cplat_internal_process_launch;

    /**
     *  @brief          起動ユーザーなどの内部指定を伴って、子プロセスを起動します。
     *  @param[in]      options      起動オプション。NULL を渡してはなりません。`identity` は参照しません。
     *  @param[in]      launch       内部の起動指定。NULL を渡してはなりません。
     *  @param[out]     process_out  起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *                               検証の後に NULL を格納してから処理を始め、成功した場合だけ書き換えます。
     *  @param[out]     stage_out    失敗した段階の格納先。NULL 可。
     *  @param[out]     detail_out   エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
     *
     *  cplat_process_start() の OS ごとの本体です。\n
     *  Linux で `launch->token` を指定した場合は、子プロセスが `setgroups()`、`setresgid()`、`setresuid()` の順に
     *  ID を切り替えます。\n
     *  Windows で `launch->token` を指定した場合は、`CreateProcessAsUserW` で起動します。
     *  呼び出し元に必要な特権がない場合は、@ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  `identity` 以外の項目の検査、結果コード、段階、詳細は、cplat_process_start() と同じです。
     */
    int cplat_internal_process_start_launch(const cplat_process_options *options,
                                            const cplat_internal_process_launch *launch, cplat_process **process_out,
                                            cplat_process_start_stage *stage_out, cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_RUNTIME_PROCESS_INTERNAL_H */
