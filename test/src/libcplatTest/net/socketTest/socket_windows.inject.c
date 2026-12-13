/* テスト対象ソース ファイルの注入用追加ソース
 * このソースはテスト対象ソースの末尾に結合されます
 * この static 変数へのアクセサーによって
 * テスト プログラムからテスト対象ソースの static 変数を初期の状態へ戻せます
 */
#ifndef _IN_TEST_SRC
    #include "socket_windows.c"
#endif /* _IN_TEST_SRC */

#include "socket_windows.inject.h"

#if defined(PLATFORM_WINDOWS)
void test_socket_windows_reset_startup(void)
{
    /* 製品のコードは Winsock の後始末を行わず、初期化の結果をプロセスの終了まで保持する。
     * 1 つのプロセスで複数のテストを実行しても、前のテストの初期化の結果が残らないように戻す。
     */
    cplat_atomic_store_i32(&s_startup_once.state, 0, CPLAT_MEMORY_ORDER_RELAXED);
    s_startup_error = 0UL;
    s_startup_done = 0;
}
#endif /* PLATFORM_WINDOWS */
