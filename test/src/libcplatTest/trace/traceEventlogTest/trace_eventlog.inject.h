/* テスト対象ソース ファイルの注入用追加ヘッダー
 * このヘッダーをテスト プログラムが参照することで
 * テスト プログラムからテスト対象ソースの static 関数にアクセスできます
 */
#ifndef TRACE_EVENTLOG_INJECT_H
#define TRACE_EVENTLOG_INJECT_H

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /* ユーザーの SID を取得していない状態へ戻す。 */
    extern void test_trace_eventlog_reset_user_sid_cache(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* TRACE_EVENTLOG_INJECT_H */
