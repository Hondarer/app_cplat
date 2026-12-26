/**
 *******************************************************************************
 *  @file           service_windows_watchdog.h
 *  @brief          Windows のサービスのウォッチドッグの内部インターフェイスを宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/26
 *  @version        1.0.0
 *
 *  SCM には生存監視の仕組みがないため、サービスのプロセスの中で `on_run` の進行を確かめ、
 *  期限まで進行がない場合にプロセスを異常終了させます。\n
 *  期限は、登録のときにサービスのレジストリ キーへ保存した値を使います。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SERVICE_WINDOWS_WATCHDOG_INTERNAL_H
#define CPLAT_SERVICE_WINDOWS_WATCHDOG_INTERNAL_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <stddef.h>
    #include <wchar.h>

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /** 期限 [ms] を保存するレジストリの値の名前 (REG_DWORD)。 */
    #define CPLAT_SERVICE_WINDOWS_WATCHDOG_VALUE_NAME L"CplatWatchdogTimeoutMilliseconds"

    /** 期限を保存するレジストリ キーのパスを格納する配列の要素数 [wchar_t] (終端 NUL を含む)。 */
    #define CPLAT_SERVICE_WINDOWS_WATCHDOG_KEY_PATH_WCHAR_COUNT 1024U

    /**
     *  @brief          期限を保存するレジストリ キーのパスを作ります。
     *  @param[in]      service_name  サービス名 (UTF-8)。NULL 不可。
     *  @param[out]     path_out      `HKEY_LOCAL_MACHINE` からの相対パスの格納先。NULL 不可。
     *  @param[in]      path_count    @p path_out の要素数 [wchar_t] (終端 NUL を含む)。
     *  @return         成功時は @ref CPLAT_OK 、失敗時は負の共通結果コードを返します。
     */
    int cplat_internal_service_windows_watchdog_make_key_path(const char *service_name, wchar_t *path_out,
                                                              size_t path_count);

    /**
     *  @brief          保存された期限を読み取り、監視と記録のスレッドを開始します。
     *  @param[in]      service_name  サービス名 (UTF-8)。NULL 不可。
     *  @return         監視を開始した場合と、期限が保存されていないため監視しない場合は @ref CPLAT_OK 、
     *                  期限の読み取りまたはスレッドの作成に失敗した場合は @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  失敗した場合は、理由を ERROR として記録します。\n
     *  @ref cplat_internal_service_windows_watchdog_enter_running を呼ぶまでは、進行のない確認を数えません。
     */
    int cplat_internal_service_windows_watchdog_start(const char *service_name);

    /**
     *  @brief          監視と記録のスレッドを終了し、資源を解放します。
     *
     *  スレッドの終了を最長で 30 [s] 待ちます。終わらない場合は、資源を解放せずにプロセスを異常終了させます。\n
     *  監視していない場合は何もしません。
     */
    void cplat_internal_service_windows_watchdog_stop(void);

    /**
     *  @brief          監視のスレッドが動いているかを返します。
     *  @return         動いている場合は 1、それ以外は 0。
     */
    int cplat_internal_service_windows_watchdog_is_active(void);

    /**
     *  @brief          SCM へ実行中を報告したことを通知し、進行のない確認を数え始めます。
     */
    void cplat_internal_service_windows_watchdog_enter_running(void);

    /**
     *  @brief          停止が始まったことを通知し、進行のない確認を数えることをやめます。
     */
    void cplat_internal_service_windows_watchdog_leave_running(void);

    /**
     *  @brief          休止から復帰したことを通知し、進行のない確認の回数を数え直します。
     */
    void cplat_internal_service_windows_watchdog_notify_resume(void);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_SERVICE_WINDOWS_WATCHDOG_INTERNAL_H */
