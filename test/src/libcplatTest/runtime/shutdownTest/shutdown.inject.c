/* テスト対象ソース ファイルの注入用追加ソース
 * このソースはテスト対象ソースの末尾に結合されます
 * この static 関数へのアクセサーによって
 * テスト プログラムからテスト対象ソースの static 関数にアクセスできます
 */
#ifndef _IN_TEST_SRC
    #include "shutdown.c"
#endif /* _IN_TEST_SRC */

#include "shutdown.inject.h"

void test_shutdown_reset_hook_once(void)
{
    const cplat_once_flag initial_once = {0};
    s_shutdown_hook_once = initial_once;
}

void test_shutdown_reset_prepare(void)
{
    const cplat_once_flag initial_once = {0};

    /* ロックの once を初期値へ戻す前に、生成済みのロックを破棄する。 */
    if (s_shutdown_lock != NULL)
    {
        cplat_local_lock_dispose(s_shutdown_lock);
        s_shutdown_lock = NULL;
    }

    s_shutdown_lock_once = initial_once;
    s_shutdown_lock_result = CPLAT_OK;
    s_shutdown_hook_result = CPLAT_OK;
}

#if defined(PLATFORM_LINUX)
void test_shutdown_signal_handler(const int signal_number)
{
    shutdown_signal_handler(signal_number);
}
#endif /* PLATFORM_LINUX */

void test_shutdown_relay_reset(void)
{
    if (s_relay_lock != NULL)
    {
        cplat_internal_local_lock_lock_or_abort(s_relay_lock);
    }

    s_relay_waiters = NULL;
    cplat_atomic_store_i32(&s_relay_active, 0, CPLAT_MEMORY_ORDER_SEQ_CST);
#if defined(PLATFORM_LINUX)
    cplat_atomic_store_i32(&s_relay_pending_signal, 0, CPLAT_MEMORY_ORDER_SEQ_CST);

    {
        const int fd = (int)cplat_atomic_load_i32(&s_relay_doorbell, CPLAT_MEMORY_ORDER_ACQUIRE);
        uint64_t value = 0U;
        ssize_t rc;

        if (fd >= 0)
        {
            rc = read(fd, &value, sizeof(value));
            (void)rc;
        }
    }
#elif defined(PLATFORM_WINDOWS)
    s_relay_waited_count = 0;
    cplat_atomic_store_i32(&s_relay_decided, 0, CPLAT_MEMORY_ORDER_SEQ_CST);
    cplat_atomic_store_i32(&s_relay_service_connected, 0, CPLAT_MEMORY_ORDER_SEQ_CST);

    if (s_relay_doorbell != NULL)
    {
        (void)ResetEvent(s_relay_doorbell);
    }

    if (s_relay_done != NULL)
    {
        (void)ResetEvent(s_relay_done);
    }
#endif /* PLATFORM_ */

    if (s_relay_lock != NULL)
    {
        cplat_local_lock_unlock(s_relay_lock);
    }
}

void *test_shutdown_relay_lock(void)
{
    cplat_call_once(&s_relay_once, init_relay);

    return s_relay_lock;
}

int test_shutdown_relay_active_count(void)
{
    const int32_t state = cplat_atomic_load_i32(&s_relay_active, CPLAT_MEMORY_ORDER_SEQ_CST);

#if defined(PLATFORM_LINUX)
    return (int)(state & SHUTDOWN_RELAY_COUNT_MASK);
#else
    return (int)state;
#endif /* PLATFORM_LINUX */
}

#if defined(PLATFORM_WINDOWS)
void test_shutdown_relay_hold(const unsigned long ctrl_type)
{
    relay_hold_for_waiters((DWORD)ctrl_type);
}

int test_shutdown_relay_query_limit(const unsigned long ctrl_type, uint64_t *limit_ms_out)
{
    return relay_query_limit((DWORD)ctrl_type, limit_ms_out);
}

int test_shutdown_relay_fits_limit(const uint64_t grace_ms, const uint64_t limit_ms)
{
    return relay_fits_limit(grace_ms, limit_ms);
}

void test_shutdown_relay_signal_done(void)
{
    (void)SetEvent(s_relay_done);
}
#endif /* PLATFORM_WINDOWS */
