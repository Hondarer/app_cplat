/* テスト対象ソース ファイルの注入用追加ヘッダー
 * このヘッダーをテスト プログラムが参照することで
 * テスト プログラムからテスト対象ソースの static 関数にアクセスできます
 */
#ifndef SHUTDOWN_INJECT_H
#define SHUTDOWN_INJECT_H

#include <stdint.h>
#include <cplat/runtime/shutdown_internal.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    extern void test_shutdown_reset_hook_once(void);
    extern void test_shutdown_reset_prepare(void);
    extern void test_shutdown_relay_reset(void);
    extern void *test_shutdown_relay_lock(void);
    extern int test_shutdown_relay_active_count(void);
    extern void test_shutdown_internal_cleanup_reset(void);
    extern int test_shutdown_internal_cleanup_count(void);
    extern int test_shutdown_internal_cleanup_max(void);
    extern void test_shutdown_invoke_internal_cleanup(void);

#if defined(PLATFORM_LINUX)
    extern void test_shutdown_signal_handler(int signal_number);
    extern int test_shutdown_prepare_signal_worker(void);
    extern void test_shutdown_wait_signal_worker(void);
    extern int test_shutdown_signal_worker_ready(void);
    extern void test_shutdown_lock(void);
    extern void test_shutdown_unlock(void);
#elif defined(PLATFORM_WINDOWS)
extern void test_shutdown_relay_hold(unsigned long ctrl_type);
extern int test_shutdown_relay_query_limit(unsigned long ctrl_type, uint64_t *limit_ms_out);
extern int test_shutdown_relay_fits_limit(uint64_t grace_ms, uint64_t limit_ms);
extern void test_shutdown_relay_signal_done(void);
#endif /* PLATFORM_ */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* SHUTDOWN_INJECT_H */
