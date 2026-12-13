/* テスト対象ソース ファイルの注入用追加ヘッダー
 * このヘッダーをテスト プログラムが参照することで
 * テスト プログラムからテスト対象ソースの static 変数を初期の状態へ戻せます
 */
#ifndef SOCKET_WINDOWS_INJECT_H
#define SOCKET_WINDOWS_INJECT_H

#include <cplat/base/platform.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

#if defined(PLATFORM_WINDOWS)
    extern void test_socket_windows_reset_startup(void);
#endif /* PLATFORM_WINDOWS */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* SOCKET_WINDOWS_INJECT_H */
