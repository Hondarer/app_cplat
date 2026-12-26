#ifndef SERVICE_WINDOWS_WATCHDOG_INJECT_H
#define SERVICE_WINDOWS_WATCHDOG_INJECT_H

#ifdef __cplusplus
extern "C"
{
#endif
    /*
     * 進行の確認を 1 回行い、期限切れの場合は 1、それ以外は 0 を返す (check_expiration の呼び出し)。
     * 監視のスレッドと同時に確認しないように、期限を長くして監視を開始してから呼び出す。
     */
    int test_service_windows_watchdog_check(void);
#ifdef __cplusplus
}
#endif

#endif /* SERVICE_WINDOWS_WATCHDOG_INJECT_H */
