/* テスト対象ソース ファイルの注入用追加ソース
 * このソースはテスト対象ソースの末尾に結合されます
 * この static 関数へのアクセサーによって
 * テスト プログラムからテスト対象ソースの static 関数にアクセスできます
 */
#ifndef _IN_TEST_SRC
    #include "trace_eventlog.c"
#endif /* _IN_TEST_SRC */

#include "trace_eventlog.inject.h"

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

/* 同じプロセスで複数のテストを実行しても、初回の取得から始められるようにする。 */
void test_trace_eventlog_reset_user_sid_cache(void)
{
    const cplat_once_flag initial_once = {0};

    s_user_sid = NULL;
    s_user_sid_once = initial_once;
}

#endif /* PLATFORM_WINDOWS */
