/**
 *******************************************************************************
 *  @file           service_session_users.h
 *  @brief          サービスのセッションのユーザーの記録の内部インターフェイスを宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  セッション識別子をキーに、ユーザーの識別子とフラグを保持します。\n
 *  ログオフのイベントへ、ログオンの時点 (またはサービスの開始の時点) に記録したユーザーを
 *  渡すために使います。OS に依存しません。
 *
 *  @par            スレッド セーフ
 *  本モジュールは排他を設けません。呼び出すスレッドは、次のものだけです。\n
 *  - Windows: 制御ハンドラーのスレッドと、サービスの開始の処理。
 *  - Linux: イベント監視スレッド。
 *
 *  @par            記録の内容
 *  要素の配列は 16 件から始め、不足したら 2 倍に確保し直します。検索は線形です。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SERVICE_SERVICE_SESSION_USERS_INTERNAL_H
#define CPLAT_SERVICE_SERVICE_SESSION_USERS_INTERNAL_H

#include <cplat/account/account.h>
#include <cplat/session/session_id.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          セッションのユーザーとフラグを記録します。
     *  @param[in]      session_id  セッション識別子。NULL 不可。
     *  @param[in]      user        ユーザーの識別子。NULL 不可。
     *  @param[in]      flags       @ref CPLAT_SERVICE_EVENT_FLAG_REMOTE などのフラグ。
     *  @return         成功時は @ref CPLAT_OK 、引数が NULL または識別子が空の場合は
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、確保に失敗した場合は
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY を返します。
     *
     *  同じセッション識別子の記録がある場合は、上書きします。\n
     *  確保に失敗した場合も、既存の記録は保たれます。
     */
    int cplat_internal_service_session_users_put(const cplat_session_id *session_id, const cplat_account_id *user,
                                                 unsigned int flags);

    /**
     *  @brief          セッションのユーザーとフラグの記録を取得します。
     *  @param[in]      session_id  セッション識別子。NULL 不可。
     *  @param[out]     user_out    ユーザーの識別子の格納先。NULL 不可。成功した場合だけ書き換えます。
     *  @param[out]     flags_out   フラグの格納先。NULL 可。成功した場合だけ書き換えます。
     *  @return         成功時は @ref CPLAT_OK 、引数が NULL の場合は @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  記録がない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
     */
    int cplat_internal_service_session_users_get(const cplat_session_id *session_id, cplat_account_id *user_out,
                                                 unsigned int *flags_out);

    /**
     *  @brief          セッションの記録を除きます。
     *  @param[in]      session_id  セッション識別子。NULL の場合と、記録がない場合は何もしません。
     */
    void cplat_internal_service_session_users_remove(const cplat_session_id *session_id);

    /**
     *  @brief          すべての記録を除き、確保した領域を解放します。
     *
     *  サービスの常駐実行の終了時 (Windows は `on_stop` の後、Linux はイベント監視スレッドの後始末) に
     *  呼び出します。
     */
    void cplat_internal_service_session_users_clear(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_SERVICE_SERVICE_SESSION_USERS_INTERNAL_H */
