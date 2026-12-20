/**
 *******************************************************************************
 *  @file           shutdown_internal.h
 *  @brief          終了処理の内部の後始末の段を共有します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/13
 *
 *  shutdown.c が提供し、cplat の内部モジュールが使う、内部の後始末の登録関数を宣言します。\n
 *  後始末の処理は、正常な終了 (`atexit`) のときに、利用者の終了コールバックの後に実行します。\n
 *  共有ライブラリの中の `atexit` の処理はアンロード時にも実行されるため、`dlclose` と
 *  `FreeLibrary` でも実行されます。シグナルやコンソールを閉じる操作の経路では実行しません。\n
 *  このヘッダーはライブラリ内部でのみ使用します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_RUNTIME_SHUTDOWN_INTERNAL_H
#define CPLAT_RUNTIME_SHUTDOWN_INTERNAL_H

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          cplat の内部の後始末の処理のコールバック関数です。
     *
     *  何度呼んでも安全に作り、解放した後はポインターを `NULL` に戻します。
     *  Windows でプロセスが終了するときは、ローダー ロックの中で、ほかのスレッドが終了した後に動きます。
     *  後始末では、排他ロックの取得、スレッドの待ち合わせ、DLL のロードとアンロードを伴う処理を行いません。
     */
    typedef void (*cplat_internal_cleanup_fn)(void);

    /**
     *  @brief          cplat の内部の後始末の処理を登録します。
     *  @param[in]      cleanup  後始末の処理のコールバック関数。NULL を渡してはなりません。
     *  @retval         CPLAT_OK                登録しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  callback が NULL です。
     *  @retval         CPLAT_ERR_LIMIT_EXCEEDED    登録簿が一杯です。開発時の上限見直しが必要です。
     *  @retval         CPLAT_ERR_UNSUPPORTED       Linux で `exec` せずに `fork()` した子から呼び出しました。
     *                                              登録せず、終了処理のロックにも触れません。
     *  @return         上記以外の失敗時は、終了処理の準備の失敗に対応する結果コードを返します。
     *
     *  登録は、資源を初めて確保した時点で 1 回だけ行います。正常な終了 (`atexit`) のとき、
     *  利用者が `cplat_shutdown_register()` で登録した終了処理の後に、登録の逆順で実行します。\n
     *  共有ライブラリの中の `atexit` の処理はアンロード時にも実行されるため、`dlclose` と
     *  `FreeLibrary` でも実行されます。シグナルやコンソールを閉じる操作の経路では実行しません。\n
     *  登録簿は固定長の配列であり、上限を超える登録は @ref CPLAT_ERR_LIMIT_EXCEEDED を返します。
     */
    int cplat_internal_cleanup_register(cplat_internal_cleanup_fn cleanup);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_RUNTIME_SHUTDOWN_INTERNAL_H */
