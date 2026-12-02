#ifndef SERVICE_WINDOWS_INJECT_H
#define SERVICE_WINDOWS_INJECT_H

#include <cplat/clock/timespan.h>
#include <cplat/service/service.h>

#ifdef __cplusplus
extern "C"
{
#endif
    /* サービス ステータス ハンドルを設定する (NULL を渡すと SCM 未接続の状態へ戻す)。 */
    void test_service_windows_set_status_handle(void *handle);

    /* テストで使うサービス ステータス ロックを設定する。 */
    void test_service_windows_set_status_lock(void *lock);

    /* サービスの定義を設定する (NULL を渡すと未設定の状態へ戻す)。 */
    void test_service_windows_set_definition(const cplat_service_definition *def);

    /* セッションの変化の通知を処理する (handle_session_change の呼び出し)。 */
    void test_service_windows_handle_session_change(unsigned long ev_type, void *ev_data);

    /* サービスの開始時のセッションのユーザーの記録を行う (record_initial_session_users の呼び出し)。 */
    void test_service_windows_record_session_users(void);

    /* 時間幅をミリ秒の DWORD へ切り上げて変換する (timespan_to_dword_milliseconds の呼び出し)。 */
    int test_service_windows_timespan_to_dword_milliseconds(cplat_timespan span, unsigned long *milliseconds_out);
#ifdef __cplusplus
}
#endif

#endif /* SERVICE_WINDOWS_INJECT_H */
