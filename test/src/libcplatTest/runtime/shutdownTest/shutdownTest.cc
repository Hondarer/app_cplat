#include <testfw.h>
#include <mock_cplat.h>
#include <mock_stdlib.h>
#include <cplat/runtime/shutdown.h>
#include <cplat/runtime/shutdown_relay.h>

#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>

#if defined(PLATFORM_LINUX)
    #include <mock_pthread.h>
    #include <mock_signal.h>
    #include <atomic>
    #include <cerrno>
    #include <condition_variable>
    #include <mutex>
    #include <poll.h>
    #include <signal.h>
    #include <sys/wait.h>
    #include <thread>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <cplat/runtime/process_windows.h>
    #include <mock_windows.h>
    #include <thread>
#endif

#include "shutdown.inject.h"

namespace
{

int g_call_count = 0;
int g_order[8] = {};
cplat_shutdown_event g_last_event = {};

void reset_records()
{
    g_call_count = 0;
    memset(g_order, 0, sizeof(g_order));
    g_last_event.reason = CPLAT_SHUTDOWN_REASON_NORMAL_EXIT;
    g_last_event.code_kind = CPLAT_SHUTDOWN_CODE_KIND_NONE;
    g_last_event.code = 0;
}

cplat_shutdown_event make_event(cplat_shutdown_reason reason, cplat_shutdown_code_kind code_kind, int code)
{
    cplat_shutdown_event event;
    event.reason = reason;
    event.code_kind = code_kind;
    event.code = code;
    return event;
}

void record_callback(const cplat_shutdown_event *event, void *context)
{
    int id = *static_cast<int *>(context);
    g_order[g_call_count++] = id;
    g_last_event = *event;
}

void print_callback(const cplat_shutdown_event *event, void *)
{
    fprintf(stderr, "reason=%d kind=%d code=%d\n", (int)event->reason, (int)event->code_kind, event->code);
}

void print_count_callback(const cplat_shutdown_event *, void *)
{
    static int count = 0;
    count++;
    fprintf(stderr, "count=%d\n", count);
}

} // namespace

class shutdownTest : public Test
{
  protected:
    NiceMock<Mock_stdlib> mock_stdlib_;

    // [サブ手順 名前=shutdownTest.SetUp]
    void SetUp() override
    {
        cplat_shutdown_reset_for_test();
        test_shutdown_reset_hook_once();
        test_shutdown_reset_prepare();
        reset_records();
        // atexit は成功を返す。
        // [状態] - atexit() から 0 を返すように既定動作を設定する。
        // [状態] - 終了フックと排他ロックの once、および準備の結果を初期値へ戻す。
        ON_CALL(mock_stdlib_, atexit(_, _, _, _)).WillByDefault(Return(0));
    }
    // [サブ手順終了]

    // [サブ手順 名前=shutdownTest.TearDown]
    void TearDown() override
    {
        cplat_shutdown_reset_for_test();
        test_shutdown_reset_hook_once();
        test_shutdown_reset_prepare();
    }
    // [サブ手順終了]
};

// shutdown callback が登録の逆順 (LIFO) で実行されることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_callbacks_are_invoked_in_lifo_order)
{
    // Arrange
    int first = 1;
    int second = 2;
    int third = 3;
    cplat_shutdown_event event = make_event(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, CPLAT_SHUTDOWN_CODE_KIND_EXIT_CODE,
                                            7); // [状態] - 終了コード 7 を持つ通常終了イベントを用意する。

    // [状態] - 記録用 callback を id 1 で登録する。
    // [状態確認] - 1 件目の cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &first));
    // [状態] - 記録用 callback を id 2 で登録する。
    // [状態確認] - 2 件目の cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &second));
    // [状態] - 記録用 callback を id 3 で登録する。
    // [状態確認] - 3 件目の cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &third));

    // Pre-Assert

    // Act
    int invoked = 0;
    int result = cplat_shutdown_invoke_for_test(
        &event, &invoked); // [手順] - shutdown イベントを指定して cplat_shutdown_invoke_for_test() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_shutdown_invoke_for_test() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, invoked);       // [確認_正常系] - invoked が 1 であること。(実行したことの確認)
    ASSERT_EQ(3, g_call_count);  // [確認_正常系] - g_call_count が 3 であること。(callback が 3 回呼ばれることの確認)
    // [確認_正常系] - g_order[0] が 3 であること。(最後に登録した callback から実行されることの確認)
    EXPECT_EQ(3, g_order[0]);
    // [確認_正常系] - g_order[1] が 2 であること。(2 番目に登録した callback が続くことの確認)
    EXPECT_EQ(2, g_order[1]);
    // [確認_正常系] - g_order[2] が 1 であること。(最初に登録した callback が最後に実行されることの確認)
    EXPECT_EQ(1, g_order[2]);
    // [確認_正常系] - g_last_event.reason が CPLAT_SHUTDOWN_REASON_NORMAL_EXIT であること。
    EXPECT_EQ(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, g_last_event.reason);
    // [確認_正常系] - g_last_event.code_kind が CPLAT_SHUTDOWN_CODE_KIND_EXIT_CODE であること。
    EXPECT_EQ(CPLAT_SHUTDOWN_CODE_KIND_EXIT_CODE, g_last_event.code_kind);
    // [確認_正常系] - g_last_event.code が 7 であること。(終了コード 7 が callback に渡ることの確認)
    EXPECT_EQ(7, g_last_event.code);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 複数回の shutdown 実行でも callback が 1 回だけ実行されることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_multiple_invoke_runs_callbacks_only_once)
{
    // Arrange
    int id = 1;
    cplat_shutdown_event event = make_event(CPLAT_SHUTDOWN_REASON_PROCESS_TERMINATING, CPLAT_SHUTDOWN_CODE_KIND_NONE,
                                            0); // [状態] - プロセス終了中イベントを用意する。

    // [状態] - 記録用 callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));

    // Pre-Assert

    // Act
    int first_invoked = 0;
    int second_invoked = 0;
    int first_result = cplat_shutdown_invoke_for_test(
        &event,
        &first_invoked); // [手順] - 1 回目として shutdown イベントを指定して cplat_shutdown_invoke_for_test() を呼び出す。
    int second_result = cplat_shutdown_invoke_for_test(
        &event,
        &second_invoked); // [手順] - 2 回目として shutdown イベントを指定して cplat_shutdown_invoke_for_test() を呼び出す。
    int register_after_shutdown = cplat_shutdown_register(
        record_callback, &id); // [手順] - shutdown 後に callback を指定して cplat_shutdown_register() を呼び出す。

    // Assert
    // [確認_正常系] - 1 回目の cplat_shutdown_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, first_result);
    EXPECT_EQ(1, first_invoked); // [確認_正常系] - first_invoked が 1 であること。(1 回目は実行されることの確認)
    // [確認_正常系] - 2 回目の cplat_shutdown_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, second_result);
    EXPECT_EQ(0, second_invoked); // [確認_正常系] - second_invoked が 0 であること。(2 回目は再実行されないことの確認)
    // [確認_正常系] - shutdown 開始後の cplat_shutdown_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, register_after_shutdown);
    // [確認_正常系] - g_call_count が 1 であること。(callback は 1 回だけ実行されることの確認)
    EXPECT_EQ(1, g_call_count);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback の実行が最終 shutdown を消費しないことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_request_callbacks_do_not_consume_final_shutdown)
{
    // Arrange
    int request_first = 1;
    int request_second = 2;
    int final_id = 3;
    cplat_shutdown_event request_event =
        make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER,
                   2); // [状態] - シグナル番号 2 の終了要求イベントを用意する。
    cplat_shutdown_event final_event = make_event(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, CPLAT_SHUTDOWN_CODE_KIND_NONE,
                                                  0); // [状態] - 通常終了の最終 shutdown イベントを用意する。

    // [状態] - 終了要求 callback を id 1 で登録する。
    // [状態確認] - 1 件目の cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(record_callback, &request_first));
    // [状態] - 終了要求 callback を id 2 で登録する。
    // [状態確認] - 2 件目の cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(record_callback, &request_second));
    // [状態] - 最終 shutdown callback を id 3 で 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &final_id));

    // Pre-Assert

    // Act
    int request_invoked = 0;
    int request_result = cplat_shutdown_request_invoke_for_test(
        &request_event,
        &request_invoked); // [手順] - 終了要求イベントを指定して cplat_shutdown_request_invoke_for_test() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, request_result);
    EXPECT_EQ(1, request_invoked); // [確認_正常系] - request_invoked が 1 であること。(実行したことの確認)
    // [確認_正常系] - g_call_count が 2 であること。(request callback が 2 件だけ実行されることの確認)
    ASSERT_EQ(2, g_call_count);
    // [確認_正常系] - g_order[0] が 2 であること。(request callback も LIFO 順で実行されることの確認)
    EXPECT_EQ(2, g_order[0]);
    // [確認_正常系] - g_order[1] が 1 であること。(最初の request callback が最後に実行されることの確認)
    EXPECT_EQ(1, g_order[1]);
    // [確認_正常系] - g_last_event.reason が CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT であること。
    EXPECT_EQ(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, g_last_event.reason);

    // Act_2
    reset_records();

    int final_invoked = 0;
    int final_result = cplat_shutdown_invoke_for_test(
        &final_event,
        &final_invoked); // [手順] - 続けて最終 shutdown のイベントを指定して cplat_shutdown_invoke_for_test() を呼び出す。

    // Assert_2
    // [確認_正常系] - cplat_shutdown_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, final_result);
    // [確認_正常系] - final_invoked が 1 であること。(final shutdown が別途実行できることの確認)
    EXPECT_EQ(1, final_invoked);
    // [確認_正常系] - g_call_count が 1 であること。(final callback は独立して 1 件実行されることの確認)
    ASSERT_EQ(1, g_call_count);
    EXPECT_EQ(3, g_order[0]); // [確認_正常系] - g_order[0] が 3 であること。(final callback が実行されることの確認)
    // [確認_正常系] - g_last_event.reason が CPLAT_SHUTDOWN_REASON_NORMAL_EXIT であること。
    EXPECT_EQ(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, g_last_event.reason);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback が 1 回だけ実行されることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_request_callback_runs_only_once)
{
    // Arrange
    int id = 1;
    cplat_shutdown_event event =
        make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER,
                   2); // [状態] - シグナル番号 2 の終了要求イベントを用意する。

    // [状態] - 終了要求 callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(record_callback, &id));

    // Pre-Assert

    // Act
    int first_invoked = 0;
    int second_invoked = 0;
    int first_result = cplat_shutdown_request_invoke_for_test(
        &event,
        &first_invoked); // [手順] - 1 回目として終了要求イベントを指定して cplat_shutdown_request_invoke_for_test() を呼び出す。
    int second_result = cplat_shutdown_request_invoke_for_test(
        &event,
        &second_invoked); // [手順] - 2 回目として終了要求イベントを指定して cplat_shutdown_request_invoke_for_test() を呼び出す。
    int register_after_request = cplat_shutdown_request_register(
        record_callback, &id); // [手順] - 通知後に callback を指定して cplat_shutdown_request_register() を呼び出す。

    // Assert
    // [確認_正常系] - 1 回目の cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, first_result);
    EXPECT_EQ(1, first_invoked); // [確認_正常系] - first_invoked が 1 であること。(1 回目は実行されることの確認)
    // [確認_正常系] - 2 回目の cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, second_result);
    EXPECT_EQ(0, second_invoked); // [確認_正常系] - second_invoked が 0 であること。(2 回目は再実行されないことの確認)
    // [確認_正常系] - 通知後の cplat_shutdown_request_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, register_after_request);
    // [確認_正常系] - g_call_count が 1 であること。(request callback は 1 回だけ実行されることの確認)
    EXPECT_EQ(1, g_call_count);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// cplat_exit が終了コードを保持したまま callback を実行することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_cplat_exit_preserves_exit_code)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);
    ON_CALL(mock_stdlib_, atexit(_, _, _, _))
        .WillByDefault(
            delegate_real_atexit); // [状態] - atexit() から libc の処理へ委譲するように既定動作を設定する。

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側でイベント内容を出力する callback を登録し、cplat_exit(7) を呼び出す。
    // Assert
    // 終了コード 7 で終了し、callback に reason=0 kind=1 code=7 のイベントが渡ること。
    // [確認_正常系] - 子プロセスが終了コード 7 で終了し、標準エラー出力が "reason=0 kind=1 code=7" と一致すること。(終了コード 7 を保持したまま callback にイベントが渡ることの確認)
    EXPECT_EXIT(
        {
            cplat_shutdown_reset_for_test();
            cplat_shutdown_register(print_callback, nullptr);
            cplat_exit(7);
        },
        ::testing::ExitedWithCode(7), "reason=0 kind=1 code=7");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// cplat_exit が範囲外 (CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE 以上) の終了コードを
// CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE へ差し替えることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_cplat_exit_clamps_code_above_range)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);
    ON_CALL(mock_stdlib_, atexit(_, _, _, _))
        .WillByDefault(
            delegate_real_atexit); // [状態] - atexit() から libc の処理へ委譲するように既定動作を設定する。

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側でイベント内容を出力する callback を登録し、下位 8 bit 切り捨てで 0 になる
    //          cplat_exit(256) を呼び出す。
    // Assert
    // 終了コードが CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE (125) へ差し替わり、
    //                callback にも code=125 のイベントが渡ること。
    // [確認_正常系] - 子プロセスが終了コード CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE で終了し、標準エラー出力が "reason=0 kind=1 code=125" と一致すること。(範囲外の終了コードが差し替わり、callback に code=125 のイベントが渡ることの確認)
    EXPECT_EXIT(
        {
            cplat_shutdown_reset_for_test();
            cplat_shutdown_register(print_callback, nullptr);
            cplat_exit(256);
        },
        ::testing::ExitedWithCode(CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE), "reason=0 kind=1 code=125");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// cplat_exit が負の終了コードも CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE へ差し替えることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_cplat_exit_clamps_negative_code)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);
    ON_CALL(mock_stdlib_, atexit(_, _, _, _))
        .WillByDefault(
            delegate_real_atexit); // [状態] - atexit() から libc の処理へ委譲するように既定動作を設定する。

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側でイベント内容を出力する callback を登録し、cplat_exit(-1) を呼び出す。
    // Assert
    // 終了コードが CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE (125) へ差し替わり、
    //                callback にも code=125 のイベントが渡ること。
    // [確認_正常系] - 子プロセスが終了コード CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE で終了し、標準エラー出力が "reason=0 kind=1 code=125" と一致すること。(負の終了コードが差し替わり、callback に code=125 のイベントが渡ることの確認)
    EXPECT_EXIT(
        {
            cplat_shutdown_reset_for_test();
            cplat_shutdown_register(print_callback, nullptr);
            cplat_exit(-1);
        },
        ::testing::ExitedWithCode(CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE), "reason=0 kind=1 code=125");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// cplat_exit が範囲上限 (CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE - 1) の終了コードを
// 差し替えずにそのまま使うことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_cplat_exit_preserves_upper_bound_code)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);
    ON_CALL(mock_stdlib_, atexit(_, _, _, _))
        .WillByDefault(
            delegate_real_atexit); // [状態] - atexit() から libc の処理へ委譲するように既定動作を設定する。

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側でイベント内容を出力する callback を登録し、
    //          範囲上限の cplat_exit(CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE - 1) を呼び出す。
    // Assert
    // 終了コード 124 のまま差し替わらずに終了し、callback にも code=124 のイベントが渡ること。
    // [確認_正常系] - 子プロセスが終了コード CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE - 1 で終了し、標準エラー出力が "reason=0 kind=1 code=124" と一致すること。(範囲上限の終了コード 124 が差し替わらず、callback に code=124 のイベントが渡ることの確認)
    EXPECT_EXIT(
        {
            cplat_shutdown_reset_for_test();
            cplat_shutdown_register(print_callback, nullptr);
            cplat_exit(CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE - 1);
        },
        ::testing::ExitedWithCode(CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE - 1), "reason=0 kind=1 code=124");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 明示的な shutdown 実行後に atexit で二重実行されないことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_explicit_invoke_prevents_atexit_double_execution)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);
    ON_CALL(mock_stdlib_, atexit(_, _, _, _))
        .WillByDefault(
            delegate_real_atexit); // [状態] - atexit() から libc の処理へ委譲するように既定動作を設定する。

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側で実行回数を出力する callback を登録し、明示的な shutdown 実行後に exit(0) を呼び出す。
    // Assert
    // 終了コード 0 で終了し、callback の実行回数が count=1 のまま二重実行されないこと。
    // [確認_正常系] - 子プロセスが終了コード 0 で終了し、標準エラー出力が "count=1" と一致すること。(callback の実行回数が 1 のまま二重実行されないことの確認)
    EXPECT_EXIT(
        {
            cplat_shutdown_event event =
                make_event(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, CPLAT_SHUTDOWN_CODE_KIND_NONE, 0);
            cplat_shutdown_reset_for_test();
            cplat_shutdown_register(print_count_callback, nullptr);
            cplat_shutdown_invoke_for_test(&event, nullptr);
            exit(0);
        },
        ::testing::ExitedWithCode(0), "count=1");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 排他ロックを生成できない場合に 2 つの登録関数が失敗して終了フックを設置せず、
// 終了処理と終了要求の実行が異常終了せずに実行対象なしで戻ることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_register_fails_when_lock_creation_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_signal> mock_signal;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif
    int id = 1;
    cplat_shutdown_event event = make_event(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, CPLAT_SHUTDOWN_CODE_KIND_NONE,
                                            0); // [状態] - 通常終了イベントを用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_create() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_)).WillOnce(Return(CPLAT_ERR_UNKNOWN));
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_malloc() が呼び出されないこと。(エントリを確保する前に失敗することの確認)
    // [Pre-Assert確認_異常系] - atexit() が呼び出されないこと。(排他ロックがないまま終了フックを設置しないことの確認)
    EXPECT_CALL(mock_stdlib_, atexit(_, _, _, _)).Times(0);
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - signal() が呼び出されないこと。(終了要求のハンドラーを設置しないことの確認)
    EXPECT_CALL(mock_signal, signal(_, _, _, _, _)).Times(0);
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - SetConsoleCtrlHandler() が呼び出されないこと。(終了要求のハンドラーを設置しないことの確認)
    EXPECT_CALL(mock_windows, SetConsoleCtrlHandler(_, _, _, _, _)).Times(0);
#endif

    // Act
    int register_result = cplat_shutdown_register(
        record_callback, &id); // [手順] - ロックの生成が失敗する状態で cplat_shutdown_register() を呼び出す。
    int request_register_result = cplat_shutdown_request_register(
        record_callback, &id); // [手順] - 続けて cplat_shutdown_request_register() を呼び出す。
    int request_invoked = 0;
    int request_invoke_result = cplat_shutdown_request_invoke_for_test(&event, &request_invoked);
    // [手順] - 通常終了イベントを指定して cplat_shutdown_request_invoke_for_test() を呼び出す。
    int invoked = 0;
    int invoke_result = cplat_shutdown_invoke_for_test(
        &event, &invoked); // [手順] - 通常終了イベントを指定して cplat_shutdown_invoke_for_test() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_shutdown_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, register_result);
    // [確認_異常系] - cplat_shutdown_request_register() の戻り値が CPLAT_ERR_UNKNOWN であること。(once のため以後の登録も失敗することの確認)
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, request_register_result);
    // [確認_異常系] - cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。(異常終了しないことの確認)
    EXPECT_EQ(CPLAT_OK, request_invoke_result);
    // [確認_異常系] - cplat_shutdown_invoke_for_test() の戻り値が CPLAT_OK であること。(異常終了しないことの確認)
    EXPECT_EQ(CPLAT_OK, invoke_result);
    // [確認_異常系] - g_call_count が 0 であること。(登録に失敗した callback が実行されないことの確認)
    EXPECT_EQ(0, g_call_count);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// atexit() に失敗した場合に 2 つの登録関数が失敗し、残りの終了フックの設置が続くことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_register_fails_when_atexit_fails)
{
    // Arrange
    int id = 1;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_signal> mock_signal;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif

    // Pre-Assert
    // [Pre-Assert確認_異常系] - atexit() が 1 回呼び出されること。
    // [Pre-Assert手順] - atexit() から -1 を返す。
    EXPECT_CALL(mock_stdlib_, atexit(_, _, _, _)).WillOnce(Return(-1));
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - signal() が 2 回呼び出されること。(atexit() の失敗後も設置を続けることの確認)
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, _, _)).Times(2).WillRepeatedly(Return(SIG_DFL));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - SetConsoleCtrlHandler() が 1 回呼び出されること。(atexit() の失敗後も設置を続けることの確認)
    // [Pre-Assert手順] - SetConsoleCtrlHandler() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetConsoleCtrlHandler(_, _, _, _, TRUE)).WillOnce(Return(TRUE));
#endif

    // Act
    int register_result = cplat_shutdown_register(
        record_callback, &id); // [手順] - atexit() が失敗する状態で cplat_shutdown_register() を呼び出す。
    int request_register_result = cplat_shutdown_request_register(
        record_callback, &id); // [手順] - 続けて cplat_shutdown_request_register() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_shutdown_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, register_result);
    // [確認_異常系] - cplat_shutdown_request_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, request_register_result);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 中断のハンドラーを設置できない場合に 2 つの登録関数が失敗し、残りの設置が続くことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_register_fails_when_interrupt_handler_installation_fails)
{
    // Arrange
    int id = 1;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_signal> mock_signal;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif

    // Pre-Assert
    // [Pre-Assert確認_異常系] - atexit() が 1 回呼び出されること。
    // [Pre-Assert手順] - atexit() から 0 を返す。
    EXPECT_CALL(mock_stdlib_, atexit(_, _, _, _)).WillOnce(Return(0));
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - signal() が SIGINT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - signal() から SIG_ERR を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, SIGINT, _)).WillOnce(Return(SIG_ERR));
    // [Pre-Assert確認_異常系] - signal() が SIGTERM を指定して 1 回呼び出されること。(SIGINT の失敗後も設置を続けることの確認)
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, SIGTERM, _)).WillOnce(Return(SIG_DFL));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - SetConsoleCtrlHandler() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetConsoleCtrlHandler() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetConsoleCtrlHandler(_, _, _, _, TRUE)).WillOnce(Return(FALSE));
#endif

    // Act
    int register_result = cplat_shutdown_register(
        record_callback, &id); // [手順] - ハンドラーの設置が失敗する状態で cplat_shutdown_register() を呼び出す。
    int request_register_result = cplat_shutdown_request_register(
        record_callback, &id); // [手順] - 続けて cplat_shutdown_request_register() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_shutdown_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, register_result);
    // [確認_異常系] - cplat_shutdown_request_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, request_register_result);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

#if defined(PLATFORM_LINUX)
// SIGINT が終了要求 callback へ報告され、処理が継続することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_sigint_is_reported_to_callback)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側でイベント内容を出力する終了要求 callback を登録し、raise(SIGINT) を発生させ、専用スレッドの処理を待つ。
    // Assert
    // callback に reason=2 kind=2 code=2 のイベントが渡り、SIGINT 後も処理が継続して終了コード 0 で終了すること。
    // [確認_正常系] - 子プロセスが終了コード 0 で終了し、標準エラー出力が正規表現 "reason=2 kind=2 code=2.*after-sigint" に一致すること。(SIGINT が callback へ報告された後も処理が継続することの確認)
    EXPECT_EXIT(
        {
            cplat_shutdown_reset_for_test();
            cplat_shutdown_request_register(print_callback, nullptr);
            raise(SIGINT);
            test_shutdown_wait_signal_worker();
            fprintf(stderr, "after-sigint\n");
            exit(0);
        },
        ::testing::ExitedWithCode(0), "reason=2 kind=2 code=2.*after-sigint");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// callback がないシグナルを最終 shutdown 後に既定処理へ戻すことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_unhandled_signal_invokes_final_callbacks_and_reraises)
{
    // Arrange
    NiceMock<Mock_signal> mock_signal;
    int id = 1;
    // [状態] - 最終 shutdown callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - signal() が SIG_DFL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, _, SIG_DFL)).WillOnce(Return(SIG_DFL));
    // [Pre-Assert確認_正常系] - raise() が SIGTERM を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - raise() から 0 を返す。
    EXPECT_CALL(mock_signal, raise(_, _, _, SIGTERM)).WillOnce(Return(0));

    // Act
    test_shutdown_signal_handler(
        SIGTERM); // [手順] - callback がない状態で SIGTERM を指定して test_shutdown_signal_handler() を呼び出す。
    test_shutdown_wait_signal_worker(); // [手順] - 専用スレッドが通知を処理し終えるまで待つ。

    // Assert
    // [確認_正常系] - g_call_count が 1 であること。(最終 shutdown callback が 1 回実行されることの確認)
    EXPECT_EQ(1, g_call_count);
    EXPECT_EQ(SIGTERM, g_last_event.code); // [確認_正常系] - g_last_event.code が SIGTERM であること。
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 処理済みの終了要求ではシグナルの既定処理を再実行しないことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_repeated_signal_request_returns_without_reraise)
{
    // Arrange
    cplat_shutdown_event event =
        make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER, SIGINT);
    // [状態] - 終了要求を処理済みの状態にする。
    // [状態確認] - cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_invoke_for_test(&event, nullptr));
    // [状態] - 専用スレッドを準備する。
    // [状態確認] - test_shutdown_prepare_signal_worker() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, test_shutdown_prepare_signal_worker());
    NiceMock<Mock_signal> mock_signal;

    // Pre-Assert
    EXPECT_CALL(mock_signal, signal(_, _, _, _, _))
        .Times(0);                                        // [Pre-Assert確認_正常系] - signal() が呼び出されないこと。
    EXPECT_CALL(mock_signal, raise(_, _, _, _)).Times(0); // [Pre-Assert確認_正常系] - raise() が呼び出されないこと。

    // Act
    test_shutdown_signal_handler(
        SIGINT); // [手順] - 終了要求処理済みの状態で SIGINT を指定して test_shutdown_signal_handler() を呼び出す。
    test_shutdown_wait_signal_worker(); // [手順] - 専用スレッドが通知を処理し終えるまで待つ。

    // Assert
    EXPECT_EQ(0, g_call_count); // [確認_正常系] - g_call_count が 0 であること。(callback が追加実行されないことの確認)
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// shutdown API が不正引数とメモリ確保失敗を通知することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_registration_and_invoke_reject_invalid_inputs)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr)).WillOnce(Return(nullptr));

    // Act
    int register_null_result = cplat_shutdown_register(
        nullptr, nullptr); // [手順] - callback に nullptr を指定して cplat_shutdown_register() を呼び出す。
    int request_register_null_result = cplat_shutdown_request_register(
        nullptr, nullptr); // [手順] - callback に nullptr を指定して cplat_shutdown_request_register() を呼び出す。
    int register_oom_result = cplat_shutdown_register(
        record_callback,
        nullptr); // [手順] - メモリ確保が失敗する状態で callback を指定して cplat_shutdown_register() を呼び出す。
    int request_register_oom_result = cplat_shutdown_request_register(
        record_callback,
        nullptr); // [手順] - メモリ確保が失敗する状態で callback を指定して cplat_shutdown_request_register() を呼び出す。
    int invoke_null_result = cplat_shutdown_invoke_for_test(
        nullptr, nullptr); // [手順] - イベントに nullptr を指定して cplat_shutdown_invoke_for_test() を呼び出す。
    int request_invoke_null_result = cplat_shutdown_request_invoke_for_test(
        nullptr,
        nullptr); // [手順] - イベントに nullptr を指定して cplat_shutdown_request_invoke_for_test() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr callback に対する cplat_shutdown_register() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, register_null_result);
    // [確認_異常系] - nullptr callback に対する cplat_shutdown_request_register() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, request_register_null_result);
    // [確認_異常系] - malloc 失敗時の cplat_shutdown_register() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, register_oom_result);
    // [確認_異常系] - malloc 失敗時の cplat_shutdown_request_register() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, request_register_oom_result);
    // [確認_異常系] - nullptr イベントに対する cplat_shutdown_invoke_for_test() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invoke_null_result);
    // [確認_異常系] - nullptr イベントに対する cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, request_invoke_null_result);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 最終 shutdown 開始後の終了要求 callback 登録を拒否することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_request_registration_after_final_shutdown_is_rejected)
{
    // Arrange
    cplat_shutdown_event event = make_event(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, CPLAT_SHUTDOWN_CODE_KIND_NONE, 0);
    // [状態] - 最終 shutdown を実行済みの状態にする。
    // [状態確認] - cplat_shutdown_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_invoke_for_test(&event, nullptr));

    // Pre-Assert

    // Act
    int result = cplat_shutdown_request_register(
        record_callback,
        nullptr); // [手順] - 最終 shutdown 開始後に callback を指定して cplat_shutdown_request_register() を呼び出す。
    int request_invoked = 1;
    int invoke_result = cplat_shutdown_request_invoke_for_test(
        &event,
        &request_invoked); // [手順] - 最終 shutdown 開始後に終了要求イベントを指定して cplat_shutdown_request_invoke_for_test() を呼び出す。

    // Assert
    // [確認_異常系] - 最終 shutdown 開始後の cplat_shutdown_request_register() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);
    // [確認_正常系] - cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, invoke_result);
    // [確認_正常系] - request_invoked が 0 であること。(最終 shutdown 開始後は終了要求 callback が実行されないことの確認)
    EXPECT_EQ(0, request_invoked);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 未実行の callback をテスト状態のリセット時に解放することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_reset_discards_pending_callbacks)
{
    // Arrange
    int id = 1;
    // [状態] - 最終 shutdown callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));
    // [状態] - 終了要求 callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(record_callback, &id));

    // Pre-Assert

    // Act
    cplat_shutdown_reset_for_test(); // [手順] - 未実行の 2 種類の callback を登録した状態で cplat_shutdown_reset_for_test() を呼び出す。

    // Assert
    // [確認_正常系] - g_call_count が 0 であること。(リセット時に callback が実行されないことの確認)
    EXPECT_EQ(0, g_call_count);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

/** 中継の通知の資源が通知を示しているかを、待たずに確かめます (テストの補助。確認は含みません)。 */
static int doorbell_is_signaled(intptr_t doorbell)
{
    struct pollfd pfd;

    pfd.fd = static_cast<int>(doorbell);
    pfd.events = POLLIN;
    pfd.revents = 0;

    return (poll(&pfd, 1, 0) > 0) ? 1 : 0;
}

/** 終了コールバックだけを登録した親で、中継の対象の登録中にシグナルを受け、登録の解除で終了する役を実行します (EXPECT_EXIT の子プロセスで実行するテストの補助。確認は含みません)。 */
static void scenario_deferred_signal_terminates_on_end()
{
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = -1;

    cplat_shutdown_reset_for_test();
    test_shutdown_relay_reset();
    cplat_shutdown_register(print_callback, nullptr);
    if (cplat_internal_shutdown_relay_begin(&waiter, &doorbell) != CPLAT_OK)
    {
        exit(2);
    }

    raise(SIGTERM);
    test_shutdown_wait_signal_worker();
    fprintf(stderr, "deferred check=%d\n", (int)cplat_internal_shutdown_relay_check(&waiter));
    fflush(stderr);
    cplat_internal_shutdown_relay_end(&waiter);
    fprintf(stderr, "returned\n");
    exit(0);
}

// 終了要求の中継の通知が、要求ごとに待機中の登録へ届くことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_notifies_waiters_on_each_request)
{
    // Arrange
    int id = 1;
    cplat_internal_shutdown_relay_waiter first = {};
    cplat_internal_shutdown_relay_waiter second = {};
    intptr_t doorbell = -1;
    intptr_t second_doorbell = -1;

    test_shutdown_relay_reset();
    // [状態] - 終了要求 callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(record_callback, &id));
    // [状態] - 1 件目を登録する。
    // [状態確認] - cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&first, &doorbell));

    // Pre-Assert

    // Act
    cplat_internal_shutdown_relay_notice before =
        cplat_internal_shutdown_relay_check(&first); // [手順] - 終了要求の前に確かめる。
    test_shutdown_signal_handler(SIGINT);            // [手順] - 1 回目の SIGINT を受ける。
    test_shutdown_wait_signal_worker();              // [手順] - 専用スレッドが通知を処理し終えるまで待つ。
    int signaled = doorbell_is_signaled(doorbell);   // [手順] - 通知の資源の状態を確かめる。
    cplat_internal_shutdown_relay_notice first_result =
        cplat_internal_shutdown_relay_check(&first); // [手順] - 1 件目で確かめる。
    int drained = doorbell_is_signaled(doorbell);    // [手順] - 確かめた後の通知の資源を確かめる。
    int second_begin = cplat_internal_shutdown_relay_begin(&second, &second_doorbell); // [手順] - 2 件目を登録する。
    test_shutdown_signal_handler(SIGINT); // [手順] - 終了要求 callback の実行後に、2 回目の SIGINT を受ける。
    test_shutdown_wait_signal_worker();   // [手順] - 専用スレッドが通知を処理し終えるまで待つ。
    cplat_internal_shutdown_relay_notice second_result =
        cplat_internal_shutdown_relay_check(&second); // [手順] - 2 件目で確かめる。
    cplat_internal_shutdown_relay_end(&first);
    cplat_internal_shutdown_relay_end(&second);

    // Assert
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE, before); // [確認_正常系] - 終了要求の前は NONE であること。
    EXPECT_EQ(1, signaled);                                // [確認_正常系] - 終了要求で通知の資源が通知を示すこと。
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, first_result); // [確認_正常系] - 1 件目が REQUEST を受けること。
    EXPECT_EQ(0, drained);             // [確認_正常系] - すべての登録が確かめた後は通知を示さないこと。
    EXPECT_EQ(CPLAT_OK, second_begin); // [確認_正常系] - 終了要求 callback を登録した親では、新しい登録が成功すること。
    // [確認_正常系] - 2 回目の要求も 2 件目へ届くこと。(要求ごとに中継できることの確認)
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, second_result);
    EXPECT_EQ(1, g_call_count);           // [確認_正常系] - 終了要求 callback が 1 回だけ実行されること。
    EXPECT_EQ(doorbell, second_doorbell); // [確認_正常系] - 2 件の登録が同じ通知の資源を受け取ること。
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback がない親の終了要求を、最後の登録の解除まで保留し、その間の新しい登録を CPLAT_ERR_CANCELED にすることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_defers_unhandled_signal_until_last_waiter_ends)
{
    // Arrange
    int id = 1;
    cplat_internal_shutdown_relay_waiter first = {};
    cplat_internal_shutdown_relay_waiter second = {};
    cplat_internal_shutdown_relay_waiter late = {};
    intptr_t doorbell = -1;

    test_shutdown_relay_reset();
    // [状態] - 最終 shutdown callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));
    // [状態] - 1 件目を登録する。
    // [状態確認] - 1 件目の cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&first, &doorbell));
    // [状態] - 2 件目を登録する。
    // [状態確認] - 2 件目の cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&second, &doorbell));
    NiceMock<Mock_signal> mock_signal;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - signal() が SIGTERM、SIG_DFL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, SIGTERM, SIG_DFL)).WillOnce(Return(SIG_DFL));
    // [Pre-Assert確認_正常系] - raise() が SIGTERM を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - raise() から 0 を返す。
    EXPECT_CALL(mock_signal, raise(_, _, _, SIGTERM)).WillOnce(Return(0));

    // Act
    test_shutdown_signal_handler(SIGTERM); // [手順] - 終了要求 callback がない状態で SIGTERM を受ける。
    test_shutdown_wait_signal_worker();    // [手順] - 専用スレッドが通知を処理し終えるまで待つ。
    int count_after_signal = g_call_count;
    int late_result = cplat_internal_shutdown_relay_begin(&late, &doorbell); // [手順] - 保留の間に新しく登録する。
    cplat_internal_shutdown_relay_notice first_result =
        cplat_internal_shutdown_relay_check(&first); // [手順] - 1 件目で確かめる。
    cplat_internal_shutdown_relay_end(&first);       // [手順] - 1 件目の登録を解除する (最後ではない)。
    int count_after_first = g_call_count;
    cplat_internal_shutdown_relay_end(&second); // [手順] - 最後の登録を解除する。

    // Assert
    EXPECT_EQ(0, count_after_signal); // [確認_正常系] - シグナルの時点では最終 shutdown callback を実行しないこと。
    // [確認_正常系] - 保留の間の新しい登録が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, late_result);
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, first_result); // [確認_正常系] - 待機中の登録へ中継が届くこと。
    // [確認_正常系] - 最後でない登録の解除では最終 shutdown callback を実行しないこと。
    EXPECT_EQ(0, count_after_first);
    EXPECT_EQ(1, g_call_count); // [確認_正常系] - 最後の登録の解除で最終 shutdown callback が 1 回実行されること。
    EXPECT_EQ(SIGTERM, g_last_event.code); // [確認_正常系] - g_last_event.code が SIGTERM であること。

    // Cleanup
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback がない親が、登録がない状態で終了要求を受けた後も、新しい登録を CPLAT_ERR_CANCELED にすることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_begin_is_canceled_after_unhandled_signal_without_waiters)
{
    // Arrange
    int id = 1;
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = -1;

    test_shutdown_relay_reset();
    // [状態] - 最終 shutdown callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));
    NiceMock<Mock_signal> mock_signal;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - signal() が SIGINT、SIG_DFL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, SIGINT, SIG_DFL)).WillOnce(Return(SIG_DFL));
    // [Pre-Assert確認_正常系] - raise() が SIGINT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - raise() から 0 を返す。
    EXPECT_CALL(mock_signal, raise(_, _, _, SIGINT)).WillOnce(Return(0));

    // Act
    test_shutdown_signal_handler(SIGINT); // [手順] - 登録がない状態で SIGINT を受ける。
    test_shutdown_wait_signal_worker();   // [手順] - 専用スレッドが通知を処理し終えるまで待つ。
    int result = cplat_internal_shutdown_relay_begin(&waiter, &doorbell); // [手順] - 新しく登録する。

    // Assert
    EXPECT_EQ(1, g_call_count);            // [確認_正常系] - 最終 shutdown callback が直ちに 1 回実行されること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, result); // [確認_正常系] - 親の終了の後の新しい登録が CPLAT_ERR_CANCELED であること。

    // Cleanup
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 保留した終了要求により、最後の登録の解除で親が同じシグナルで終了することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_deferred_signal_terminates_parent_with_same_signal)
{
    // Arrange
    // EXPECT_EXIT の子プロセスは exit で fixture を破棄しないため、子プロセス側の mock 登録を解放対象外にする。
    testing::Mock::AllowLeak(&mock_stdlib_);

    // Pre-Assert

    // Act
    // [手順] - 子プロセス側で終了コールバックだけを登録し、中継の対象を登録して raise(SIGTERM) を発生させた後、登録を解除する。
    // Assert
    // [確認_正常系] - 子プロセスが SIGTERM で終了し、標準エラー出力が正規表現 "deferred check=1.*reason=2 kind=2 code=15" に一致すること。(シグナルの時点では終了せず、登録の解除で終了コールバックの後に同じシグナルで終了し、解除から戻らないことの確認)
    EXPECT_EXIT(scenario_deferred_signal_terminates_on_end(), ::testing::KilledBySignal(SIGTERM),
                "deferred check=1.*reason=2 kind=2 code=15");
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback がない親が、中継の登録の開始の直後に終了要求を受けた場合、登録を待機中に数えずに CPLAT_ERR_CANCELED を返し、親の終了を保留しないことの確認 (AC-34)
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_begin_is_canceled_when_signal_arrives_during_registration)
{
    // Arrange
    int id = 1;
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = -1;
    cplat_local_lock *relay_lock = static_cast<cplat_local_lock *>(test_shutdown_relay_lock());

    test_shutdown_relay_reset();
    // [状態] - 中継の一覧の排他ロックを作る。
    // [状態確認] - 中継の一覧の排他ロックが NULL でないこと。
    ASSERT_NE(nullptr, relay_lock);
    // [状態] - 最終 shutdown callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_signal> mock_signal;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 中継の一覧以外の排他ロックは任意の回数取得されること。
    // [Pre-Assert確認_正常系] - 中継の一覧の排他ロックが 1 回だけ取得されること。(取り消した登録は解除しないことの確認)
    // [Pre-Assert手順] - 登録の排他ロックを取得した直後に、同じスレッドで SIGTERM を受け、専用スレッドが通知を処理し終えるまで待つ。
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(relay_lock, _))
        .WillOnce(
            [](cplat_local_lock *lock, cplat_timespan timeout)
            {
                const int rc = delegate_real_cplat_local_lock_lock(lock, timeout);
                test_shutdown_signal_handler(SIGTERM);
                test_shutdown_wait_signal_worker();
                return rc;
            });
    // [Pre-Assert確認_正常系] - signal() が SIGTERM、SIG_DFL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, SIGTERM, SIG_DFL)).WillOnce(Return(SIG_DFL));
    // [Pre-Assert確認_正常系] - raise() が SIGTERM を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - raise() から 0 を返す。
    EXPECT_CALL(mock_signal, raise(_, _, _, SIGTERM)).WillOnce(Return(0));

    // Act
    int result = cplat_internal_shutdown_relay_begin(&waiter, &doorbell); // [手順] - 中継の対象として登録を始める。
    int count_after_begin = g_call_count;
    int active = test_shutdown_relay_active_count();

    // Assert
    // [確認_正常系] - 終了要求の直後に登録を始めた実行が CPLAT_ERR_CANCELED を返すこと。
    EXPECT_EQ(CPLAT_ERR_CANCELED, result);
    EXPECT_EQ(1, count_after_begin); // [確認_正常系] - 保留せずに最終 shutdown callback を 1 回実行すること。
    EXPECT_EQ(0, active);            // [確認_正常系] - 取り消した登録が待機中に数えられていないこと。

    // Cleanup
    // 後始末も中継の一覧の排他ロックを使うため、その前に排他ロックの期待を検証して外す。
    Mock::VerifyAndClearExpectations(&mock_cplat);
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback がない親が、中継の登録の完了の直後に終了要求を受けた場合、登録した実行へ中継し、登録の解除まで親の終了を保留することの確認 (AC-34 の境界)
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_begin_is_relayed_when_signal_arrives_after_registration)
{
    // Arrange
    int id = 1;
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = -1;
    cplat_local_lock *relay_lock = static_cast<cplat_local_lock *>(test_shutdown_relay_lock());

    test_shutdown_relay_reset();
    // [状態] - 中継の一覧の排他ロックを作る。
    // [状態確認] - 中継の一覧の排他ロックが NULL でないこと。
    ASSERT_NE(nullptr, relay_lock);
    // [状態] - 最終 shutdown callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(record_callback, &id));
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_signal> mock_signal;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_unlock(_))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 中継の一覧以外の排他ロックは任意の回数解放されること。
    // [Pre-Assert確認_正常系] - 中継の一覧の排他ロックが、登録、確認、解除で 3 回解放されること。
    // [Pre-Assert手順] - 登録の排他ロックを解放した直後に、同じスレッドで SIGTERM を受け、専用スレッドが通知を処理し終えるまで待つ。2 回目以降は実処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_local_lock_unlock(relay_lock))
        .Times(3)
        .WillOnce(
            [](cplat_local_lock *lock)
            {
                delegate_real_cplat_local_lock_unlock(lock);
                test_shutdown_signal_handler(SIGTERM);
                test_shutdown_wait_signal_worker();
            })
        .WillRepeatedly(delegate_real_cplat_local_lock_unlock);
    // [Pre-Assert確認_正常系] - signal() が SIGTERM、SIG_DFL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - signal() から SIG_DFL を返す。
    EXPECT_CALL(mock_signal, signal(_, _, _, SIGTERM, SIG_DFL)).WillOnce(Return(SIG_DFL));
    // [Pre-Assert確認_正常系] - raise() が SIGTERM を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - raise() から 0 を返す。
    EXPECT_CALL(mock_signal, raise(_, _, _, SIGTERM)).WillOnce(Return(0));

    // Act
    int result = cplat_internal_shutdown_relay_begin(&waiter, &doorbell); // [手順] - 中継の対象として登録する。
    int count_after_begin = g_call_count;
    cplat_internal_shutdown_relay_notice check_result =
        cplat_internal_shutdown_relay_check(&waiter); // [手順] - 登録した実行で確かめる。
    cplat_internal_shutdown_relay_end(&waiter);       // [手順] - 最後の登録を解除する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);     // [確認_正常系] - 登録を終えた後の終了要求では、登録が成功していること。
    EXPECT_EQ(0, count_after_begin); // [確認_正常系] - シグナルの時点では最終 shutdown callback を実行しないこと。
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, check_result); // [確認_正常系] - 登録した実行へ中継が届くこと。
    EXPECT_EQ(1, g_call_count); // [確認_正常系] - 最後の登録の解除で最終 shutdown callback が 1 回実行されること。

    // Cleanup
    // 後始末も中継の一覧の排他ロックを使うため、その前に排他ロックの期待を検証して外す。
    Mock::VerifyAndClearExpectations(&mock_cplat);
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]
/** fork() の子が親へ渡す観測の結果です (テストの補助)。 */
struct fork_child_report
{
    int ready_before;             /* 子の専用スレッドの有無 */
    int register_result;          /* 子での cplat_shutdown_register() の戻り値 */
    int request_register_result;  /* 子での cplat_shutdown_request_register() の戻り値 */
    int relay_result;             /* 子での cplat_internal_shutdown_relay_begin() の戻り値 */
    int internal_cleanup_result;  /* 子での cplat_internal_cleanup_register() の戻り値 */
};

/** 呼ばれた場合に、子プロセスを終了コード 4 で終えます (テストの補助。確認は含みません)。 */
static void exit_child_callback(const cplat_shutdown_event *, void *)
{
    _exit(4);
}

/** 子の拒否テストで登録に渡す何もしないコールバックです (テストの補助。確認は含みません)。 */
static void noop_shutdown_callback(const cplat_shutdown_event *, void *) {}

/** 子の拒否テストで登録に渡す何もしない内部の後始末です (テストの補助。確認は含みません)。 */
static void noop_internal_cleanup(void) {}

/** exit() の経路の観測に使うパイプの書き込み記述子です (テストの補助)。 */
static int g_exit_notify_fd = -1;

/** 子の exit() で親の終了コールバックが呼ばれたことを知らせます (テストの補助。確認は含みません)。 */
static void notify_exit_shutdown_callback(const cplat_shutdown_event *, void *)
{
    if (g_exit_notify_fd >= 0)
    {
        const char ch = 'S';
        ssize_t written = write(g_exit_notify_fd, &ch, 1U);
        (void)written;
    }
}

/** 子の exit() で親の内部の後始末が呼ばれたことを知らせます (テストの補助。確認は含みません)。 */
static void notify_exit_internal_cleanup(void)
{
    if (g_exit_notify_fd >= 0)
    {
        const char ch = 'I';
        ssize_t written = write(g_exit_notify_fd, &ch, 1U);
        (void)written;
    }
}

/** 子の exit() で実際に atexit が動いたことを知らせます (テストの補助。確認は含みません)。 */
static void notify_exit_atexit_marker(void)
{
    if (g_exit_notify_fd >= 0)
    {
        const char ch = 'A';
        ssize_t written = write(g_exit_notify_fd, &ch, 1U);
        (void)written;
    }
}

/** 子プロセスの観測の結果を、親へのパイプへ書きます (テストの補助。確認は含みません)。 */
static void write_child_report(int fd, const fork_child_report *report)
{
    ssize_t written = write(fd, report, sizeof(*report));
    (void)written;
}

/** fork() した子で body を実行し、子の観測の結果と終了の状態を受け取ります。受け取れた場合は 1 を返します (テストの補助。確認は含みません)。 */
static int run_in_forked_child(void (*body)(int), fork_child_report *report, int *status)
{
    int fds[2];
    size_t received = 0U;

    if (pipe(fds) != 0)
    {
        return 0;
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        close(fds[0]);
        close(fds[1]);
        return 0;
    }

    if (pid == 0)
    {
        close(fds[0]);
        body(fds[1]);
        _exit(3);
    }

    close(fds[1]);
    while (received < sizeof(*report))
    {
        ssize_t n = read(fds[0], reinterpret_cast<char *>(report) + received, sizeof(*report) - received);
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        if (n <= 0)
        {
            break;
        }
        received += static_cast<size_t>(n);
    }
    close(fds[0]);

    while (waitpid(pid, status, 0) < 0)
    {
        if (errno != EINTR)
        {
            return 0;
        }
    }

    return (received == sizeof(*report)) ? 1 : 0;
}

/** 登録し直さずに SIGTERM を受ける子の役を実行します (fork() の子で実行するテストの補助。確認は含みません)。 */
static void child_receives_signal_without_reregistration(int fd)
{
    fork_child_report report = {};

    report.ready_before = test_shutdown_signal_worker_ready();
    write_child_report(fd, &report);
    raise(SIGTERM);
}

/** 登録と中継開始の 4 関数を呼び、結果を報告する子の役を実行します (fork() の子で実行するテストの補助。確認は含みません)。 */
static void child_calls_register_and_relay(int fd)
{
    fork_child_report report = {};
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = -1;

    /* ロックへ触れて停止した場合に、確実にテストを失敗させる。 */
    (void)alarm(10U);
    report.ready_before = test_shutdown_signal_worker_ready();
    report.register_result = cplat_shutdown_register(noop_shutdown_callback, nullptr);
    report.request_register_result = cplat_shutdown_request_register(noop_shutdown_callback, nullptr);
    report.relay_result = cplat_internal_shutdown_relay_begin(&waiter, &doorbell);
    report.internal_cleanup_result = cplat_internal_cleanup_register(noop_internal_cleanup);
    write_child_report(fd, &report);
    _exit(0);
}

// fork() した子が終了要求を受けると、終了要求 callback を呼ばずに既定の動作で終了することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_forked_child_terminates_by_default_without_reregistration)
{
    // Arrange
    fork_child_report report = {};
    int status = 0;

    // [状態] - 子で呼ばれると終了コード 4 で終える終了要求 callback を、親で登録する。
    // [状態確認] - cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(exit_child_callback, nullptr));
    // [状態確認] - 親に専用スレッドがあること。
    ASSERT_EQ(1, test_shutdown_signal_worker_ready());

    // Pre-Assert

    // Act
    int ran = run_in_forked_child(child_receives_signal_without_reregistration, &report,
                                  &status); // [手順] - fork() した子で、raise(SIGTERM) を発生させる。

    // Assert
    EXPECT_EQ(1, ran);                 // [確認_正常系] - 子の観測の結果と終了の状態を受け取れること。
    EXPECT_EQ(0, report.ready_before); // [確認_正常系] - 子に専用スレッドがないこと。(fork() の子で印が立つことの確認)
    // [確認_正常系] - 子がシグナルで終了したこと。(終了要求 callback が呼ばれず、処理も続かないことの確認)
    EXPECT_TRUE(WIFSIGNALED(status));
    EXPECT_EQ(SIGTERM,
              WTERMSIG(status)); // [確認_正常系] - 子が SIGTERM で終了したこと。(既定の動作で終了することの確認)
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 親の別スレッドが終了処理のロックを保持した状態で fork() しても、子での登録 3 関数と中継開始が停止せずに CPLAT_ERR_UNSUPPORTED を返すことの確認 (BL-002)
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_forked_child_rejects_register_and_relay_even_when_lock_held)
{
    // Arrange
    fork_child_report report = {};
    int status = 0;
    std::mutex mutex;
    std::condition_variable cv;
    bool locked = false;
    bool release = false;

    // [状態] - 親で終了処理を準備する。
    // [状態確認] - test_shutdown_prepare_signal_worker() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, test_shutdown_prepare_signal_worker());
    // [状態確認] - 親に専用スレッドがあること。
    ASSERT_EQ(1, test_shutdown_signal_worker_ready());

    std::thread holder(
        [&mutex, &cv, &locked, &release]()
        {
            test_shutdown_lock();
            {
                std::lock_guard<std::mutex> guard(mutex);
                locked = true;
            }
            cv.notify_one();
            {
                std::unique_lock<std::mutex> guard(mutex);
                cv.wait(guard, [&release]() { return release; });
            }
            test_shutdown_unlock();
        });

    {
        std::unique_lock<std::mutex> guard(mutex);
        cv.wait(guard, [&locked]() { return locked; });
    }

    // Pre-Assert

    // Act
    int ran = run_in_forked_child(
        child_calls_register_and_relay, &report,
        &status); // [手順] - 親の別スレッドが終了処理のロックを保持した状態で fork() し、子で登録 3 関数と中継開始を呼び出す。

    {
        std::lock_guard<std::mutex> guard(mutex);
        release = true;
    }
    cv.notify_one();
    holder.join();

    // Assert
    EXPECT_EQ(1, ran);                 // [確認_異常系] - 子が停止せず、観測の結果と終了の状態を受け取れること。
    EXPECT_EQ(0, report.ready_before); // [確認_異常系] - 子に専用スレッドがないこと。
    // [確認_異常系] - 子での cplat_shutdown_register() が CPLAT_ERR_UNSUPPORTED を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, report.register_result);
    // [確認_異常系] - 子での cplat_shutdown_request_register() が CPLAT_ERR_UNSUPPORTED を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, report.request_register_result);
    // [確認_異常系] - 子での cplat_internal_shutdown_relay_begin() が CPLAT_ERR_UNSUPPORTED を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, report.relay_result);
    // [確認_異常系] - 子での cplat_internal_cleanup_register() が CPLAT_ERR_UNSUPPORTED を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, report.internal_cleanup_result);
    EXPECT_TRUE(WIFEXITED(status));    // [確認_異常系] - 子が終了コードで終了したこと。
    EXPECT_EQ(0, WEXITSTATUS(status)); // [確認_異常系] - 子の終了コードが 0 であること。
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// fork() した子が exit() で終了しても、親が登録した終了コールバックと内部の後始末が呼ばれないことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_forked_child_exit_skips_parent_callbacks_and_internal_cleanup)
{
    // Arrange
    int fds[2];
    char observed[16] = {};
    size_t received = 0U;
    int status = 0;

    test_shutdown_internal_cleanup_reset();
    // 子プロセスが exit(0) で終わるため、テスト フィクスチャが持つ mock_stdlib_ は破棄されない。
    testing::Mock::AllowLeak(&mock_stdlib_);
    // [状態] - 子の exit() で実際に atexit() の登録が実行されるよう、atexit() の委譲を実関数へ切り替える。
    ON_CALL(mock_stdlib_, atexit(_, _, _, _)).WillByDefault(delegate_real_atexit);
    // [状態確認] - 観測用のパイプを作成できること。
    ASSERT_EQ(0, pipe(fds));
    g_exit_notify_fd = fds[1];
    // [状態] - cplat の atexit() より先に登録し、LIFO 順で後に実行される目印で atexit() の実行を確かめる。
    // [状態確認] - delegate_real_atexit() の戻り値が 0 であること。
    ASSERT_EQ(0, delegate_real_atexit(__FILE__, __LINE__, __func__, notify_exit_atexit_marker));
    // [状態] - 親で終了コールバックと内部の後始末を登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(notify_exit_shutdown_callback, nullptr));
    // [状態確認] - cplat_internal_cleanup_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_cleanup_register(notify_exit_internal_cleanup));

    // Pre-Assert

    // Act
    pid_t pid = fork(); // [手順] - fork() した子で exit(0) を呼び出す。
    ASSERT_GE(pid, 0);  // [確認_正常系] - fork() が成功すること。
    if (pid == 0)
    {
        close(fds[0]);
        exit(0);
    }

    close(fds[1]);
    while (received < sizeof(observed))
    {
        ssize_t n = read(fds[0], observed + received, sizeof(observed) - received);
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        if (n <= 0)
        {
            break;
        }
        received += static_cast<size_t>(n);
    }
    close(fds[0]);
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
    {
    }

    // Assert
    EXPECT_TRUE(WIFEXITED(status));    // [確認_正常系] - 子が通常終了したこと。
    EXPECT_EQ(0, WEXITSTATUS(status)); // [確認_正常系] - 子の終了コードが 0 であること。
    // [確認_正常系] - received が 1U であること。(親の終了コールバック ('S') と内部の後始末 ('I') が呼ばれないことの確認)
    EXPECT_EQ(1U, received);
    // [確認_正常系] - observed[0] が 'A' であること。(子の exit() で atexit() の目印が届いたことの確認)
    EXPECT_EQ('A', observed[0]);

    // Cleanup
    g_exit_notify_fd = -1;
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// fork() した子が cplat_exit() で終了しても、親が登録した終了コールバックと内部の後始末が呼ばれないことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_forked_child_cplat_exit_skips_parent_callbacks_and_internal_cleanup)
{
    // Arrange
    int fds[2];
    char observed[16] = {};
    size_t received = 0U;
    int status = 0;

    test_shutdown_internal_cleanup_reset();
    // 子プロセスが cplat_exit(0) で終わるため、テスト フィクスチャが持つ mock_stdlib_ は破棄されない。
    testing::Mock::AllowLeak(&mock_stdlib_);
    // [状態] - 子の cplat_exit() で実際に atexit() の登録が動くよう、atexit() の委譲を実関数へ切り替える。
    ON_CALL(mock_stdlib_, atexit(_, _, _, _)).WillByDefault(delegate_real_atexit);
    // [状態確認] - 観測用のパイプを作成できること。
    ASSERT_EQ(0, pipe(fds));
    g_exit_notify_fd = fds[1];
    // [状態] - cplat の atexit() の登録より先に登録し、LIFO 順で後に実行される目印で、atexit() の登録が動いたことを確かめる。ほかのテストが登録した目印が残る場合は、複数回届く。
    // [状態確認] - delegate_real_atexit() の戻り値が 0 であること。
    ASSERT_EQ(0, delegate_real_atexit(__FILE__, __LINE__, __func__, notify_exit_atexit_marker));
    // [状態] - 親で終了コールバックと内部の後始末を登録する。
    // [状態確認] - cplat_shutdown_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_register(notify_exit_shutdown_callback, nullptr));
    // [状態確認] - cplat_internal_cleanup_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_cleanup_register(notify_exit_internal_cleanup));

    // Pre-Assert

    // Act
    pid_t pid = fork(); // [手順] - fork() した子で cplat_exit(0) を呼び出す。
    ASSERT_GE(pid, 0);  // [確認_正常系] - fork() が成功すること。
    if (pid == 0)
    {
        close(fds[0]);
        cplat_exit(0);
    }

    close(fds[1]);
    while (received < sizeof(observed))
    {
        ssize_t n = read(fds[0], observed + received, sizeof(observed) - received);
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        if (n <= 0)
        {
            break;
        }
        received += static_cast<size_t>(n);
    }
    close(fds[0]);
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
    {
    }
    std::string observed_text(observed, received);

    // Assert
    EXPECT_TRUE(WIFEXITED(status));    // [確認_正常系] - 子が通常終了したこと。
    EXPECT_EQ(0, WEXITSTATUS(status)); // [確認_正常系] - 子の終了コードが 0 であること。
    // [確認_正常系] - 子の cplat_exit() で、atexit() で登録した目印 ('A') が届くこと。(終了処理が動いたことの確認)
    EXPECT_NE(std::string::npos, observed_text.find('A'));
    // [確認_正常系] - 目印 ('A') 以外が届かず、親の終了コールバック ('S') と内部の後始末 ('I') が呼ばれないこと。
    EXPECT_EQ(std::string::npos, observed_text.find_first_not_of('A'));

    // Cleanup
    g_exit_notify_fd = -1;
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]
#elif defined(PLATFORM_WINDOWS)
// コンソール イベントが終了要求 callback へ報告されることの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_console_event_is_reported_to_callback)
{
    // Arrange
    int id = 1;
    cplat_shutdown_event event =
        make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE,
                   CTRL_C_EVENT); // [状態] - CTRL_C_EVENT を模擬したイベントを用意する。

    // [状態] - 記録用の終了要求 callback を 1 件登録する。
    // [状態確認] - cplat_shutdown_request_register() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_shutdown_request_register(record_callback, &id));

    // Pre-Assert

    // Act
    int invoked = 0;
    int result = cplat_shutdown_request_invoke_for_test(
        &event,
        &invoked); // [手順] - CTRL_C_EVENT 相当の終了要求イベントを指定して cplat_shutdown_request_invoke_for_test() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_shutdown_request_invoke_for_test() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, result);
    EXPECT_EQ(1, invoked);      // [確認_正常系] - invoked が 1 であること。(実行したことの確認)
    EXPECT_EQ(1, g_call_count); // [確認_正常系] - g_call_count が 1 であること。(callback が 1 回実行されることの確認)
    // [確認_正常系] - g_last_event.reason が CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT であること。
    EXPECT_EQ(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, g_last_event.reason);
    // [確認_正常系] - g_last_event.code_kind が CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE であること。
    EXPECT_EQ(CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE, g_last_event.code_kind);
    // [確認_正常系] - g_last_event.code が CTRL_C_EVENT と一致すること。
    EXPECT_EQ((int)CTRL_C_EVENT, g_last_event.code);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

/** SystemParametersInfoW の pvParam へ値を書く動作を作ります (テストの補助。確認は含みません)。 */
static auto set_spi_value(int value)
{
    return [value](const char *, const int, const char *, UINT, UINT, PVOID param, UINT)
    {
        *static_cast<int *>(param) = value;
        return TRUE;
    };
}

// 時間の上限があるコンソール制御イベントごとに、対応するシステムのパラメーターを取得することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_queries_limit_parameter_per_console_event)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    uint64_t close_limit = 0U;
    uint64_t logoff_limit = 0U;
    uint64_t shutdown_limit = 0U;
    uint64_t service_limit = 0U;
    uint64_t failed_limit = 0U;

    test_shutdown_relay_reset();

    // Pre-Assert
    // [Pre-Assert確認_正常系] - SPI_GETHUNGAPPTIMEOUT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - 上限 5100 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, SystemParametersInfoW(_, _, _, SPI_GETHUNGAPPTIMEOUT, 0U, _, 0U))
        .WillOnce(set_spi_value(5100));
    // [Pre-Assert確認_正常系] - SPI_GETWAITTOKILLTIMEOUT を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - 上限 5200、5300 を順に設定して TRUE を返し、3 回目は FALSE を返す。
    EXPECT_CALL(mock_windows, SystemParametersInfoW(_, _, _, SPI_GETWAITTOKILLTIMEOUT, 0U, _, 0U))
        .WillOnce(set_spi_value(5200))
        .WillOnce(set_spi_value(5300))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - SPI_GETWAITTOKILLSERVICETIMEOUT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - 上限 20000 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, SystemParametersInfoW(_, _, _, SPI_GETWAITTOKILLSERVICETIMEOUT, 0U, _, 0U))
        .WillOnce(set_spi_value(20000));

    // Act
    int close_ok =
        test_shutdown_relay_query_limit(CTRL_CLOSE_EVENT, &close_limit); // [手順] - CTRL_CLOSE_EVENT で取得する。
    int logoff_ok =
        test_shutdown_relay_query_limit(CTRL_LOGOFF_EVENT, &logoff_limit); // [手順] - CTRL_LOGOFF_EVENT で取得する。
    int shutdown_ok = test_shutdown_relay_query_limit(CTRL_SHUTDOWN_EVENT,
                                                      &shutdown_limit); // [手順] - SCM へ接続していない状態で取得する。
    cplat_internal_shutdown_set_service_connected(1);                   // [手順] - SCM へ接続した状態にする。
    int service_ok =
        test_shutdown_relay_query_limit(CTRL_SHUTDOWN_EVENT, &service_limit); // [手順] - SCM へ接続した状態で取得する。
    cplat_internal_shutdown_set_service_connected(0);
    int failed_ok = test_shutdown_relay_query_limit(CTRL_LOGOFF_EVENT, &failed_limit); // [手順] - 取得に失敗させる。

    // Assert
    EXPECT_EQ(1, close_ok);         // [確認_正常系] - CTRL_CLOSE_EVENT の上限を取得できること。
    EXPECT_EQ(5100U, close_limit);  // [確認_正常系] - close_limit が 5100 であること。
    EXPECT_EQ(1, logoff_ok);        // [確認_正常系] - CTRL_LOGOFF_EVENT の上限を取得できること。
    EXPECT_EQ(5200U, logoff_limit); // [確認_正常系] - logoff_limit が 5200 であること。
    EXPECT_EQ(1, shutdown_ok);      // [確認_正常系] - CTRL_SHUTDOWN_EVENT の上限を取得できること。
    // [確認_正常系] - SCM へ接続していない場合は SPI_GETWAITTOKILLTIMEOUT の値であること。
    EXPECT_EQ(5300U, shutdown_limit);
    EXPECT_EQ(1, service_ok); // [確認_正常系] - SCM へ接続した場合も上限を取得できること。
    // [確認_正常系] - SCM へ接続した場合は SPI_GETWAITTOKILLSERVICETIMEOUT の値であること。
    EXPECT_EQ(20000U, service_limit);
    EXPECT_EQ(0, failed_ok); // [確認_異常系] - 取得の失敗が 0 であること。
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// SystemParametersInfoW の mock を注入しない場合に、実関数へ委譲して OS の値を取得することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_query_limit_delegates_to_real_system_parameters_without_mock)
{
    // Arrange
    int expected_value = -1;
    uint64_t close_limit = 0U;
    BOOL expected_ok = SystemParametersInfoW(
        SPI_GETHUNGAPPTIMEOUT, 0U, &expected_value,
        0U); // [状態] - SystemParametersInfoW() を直接呼び出し、SPI_GETHUNGAPPTIMEOUT の OS の値を取得しておく。
    ASSERT_TRUE(expected_ok); // [状態確認] - SystemParametersInfoW() の戻り値が TRUE であること。

    test_shutdown_relay_reset();

    // Pre-Assert

    // Act
    int close_ok = test_shutdown_relay_query_limit(
        CTRL_CLOSE_EVENT,
        &close_limit); // [手順] - Mock_windows を生成しない状態で、CTRL_CLOSE_EVENT を指定して test_shutdown_relay_query_limit() を呼び出す。

    // Assert
    EXPECT_EQ(1, close_ok); // [確認_正常系] - test_shutdown_relay_query_limit() の戻り値が 1 であること。
    // [確認_正常系] - close_limit が expected_value と一致すること。(mock が実関数へ委譲して OS の値を返したことの確認)
    EXPECT_EQ(static_cast<uint64_t>(expected_value), close_limit);
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 「猶予時間 + 回収の上限 <= 取得した上限 - 1000 [ms]」の判定の境界の確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_limit_fit_boundary)
{
    // Arrange

    // Pre-Assert

    // Act
    int fits = test_shutdown_relay_fits_limit(1000U, 5000U);       // [手順] - 1000 + 3000 = 5000 - 1000 で判定する。
    int over = test_shutdown_relay_fits_limit(1001U, 5000U);       // [手順] - 1 [ms] 超える猶予時間で判定する。
    int zero_fits = test_shutdown_relay_fits_limit(0U, 4000U);     // [手順] - 猶予時間 0 と上限 4000 で判定する。
    int too_short = test_shutdown_relay_fits_limit(0U, 3999U);     // [手順] - 回収の上限も収まらない上限で判定する。
    int huge = test_shutdown_relay_fits_limit(UINT64_MAX, 20000U); // [手順] - 表せない猶予時間で判定する。

    // Assert
    EXPECT_EQ(1, fits);      // [確認_正常系] - 境界ちょうどは満たすこと。
    EXPECT_EQ(0, over);      // [確認_正常系] - 境界を超えると満たさないこと。
    EXPECT_EQ(1, zero_fits); // [確認_正常系] - 猶予時間 0 で上限 4000 は満たすこと。
    EXPECT_EQ(0, too_short); // [確認_正常系] - 上限 3999 は満たさないこと。
    EXPECT_EQ(0, huge);      // [確認_正常系] - 表せない猶予時間は満たさないこと。
}
// [サブ手順参照 名前=shutdownTest.TearDown]

/** 別のスレッドが始めた終了の保留の通知が、登録した実行へ届くまで、最長 10 秒待つ (テストの補助。確認は含まない)。 */
static cplat_internal_shutdown_relay_notice wait_until_relay_notified(cplat_internal_shutdown_relay_waiter *waiter)
{
    const ULONGLONG started = GetTickCount64();
    cplat_internal_shutdown_relay_notice notice = cplat_internal_shutdown_relay_check(waiter);

    while (notice == CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE && GetTickCount64() - started < 10000U)
    {
        Sleep(10);
        notice = cplat_internal_shutdown_relay_check(waiter);
    }

    return notice;
}

// 時間の上限があるイベントで、上限に収まる実行は待ち、収まらない実行のジョブを直ちに強制終了することの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_limited_event_waits_fitting_and_forces_others)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_internal_shutdown_relay_waiter fitting = {};
    cplat_internal_shutdown_relay_waiter exceeding = {};
    cplat_internal_shutdown_relay_waiter late = {};
    intptr_t doorbell = 0;
    HANDLE fitting_job = reinterpret_cast<HANDLE>(0x700);
    HANDLE exceeding_job = reinterpret_cast<HANDLE>(0x701);

    test_shutdown_relay_reset();
    fitting.grace_ms = 1000U;
    fitting.job = fitting_job;
    exceeding.grace_ms = 20000U;
    exceeding.job = exceeding_job;
    // [状態] - 上限に収まる実行を登録する。
    // [状態確認] - cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&fitting, &doorbell));
    // [状態] - 収まらない実行を登録する。
    // [状態確認] - cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&exceeding, &doorbell));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - SPI_GETHUNGAPPTIMEOUT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - 上限 5000 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, SystemParametersInfoW(_, _, _, SPI_GETHUNGAPPTIMEOUT, 0U, _, 0U))
        .WillOnce(set_spi_value(5000));

    // [Pre-Assert確認_正常系] - 収まらない実行のジョブを、終了コード CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE で 1 回強制終了すること。
    // [Pre-Assert手順] - TerminateJobObject() から TRUE を返す。
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, exceeding_job, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
        .WillOnce(Return(TRUE));
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, fitting_job, _))
        .Times(0); // [Pre-Assert確認_正常系] - 収まる実行のジョブは強制終了しないこと。

    // Act
    std::thread handler([]()
                        { test_shutdown_relay_hold(CTRL_CLOSE_EVENT); }); // [手順] - CTRL_CLOSE_EVENT の保留を始める。
    // [手順] - 収まる実行で確かめる。
    cplat_internal_shutdown_relay_notice fitting_result = wait_until_relay_notified(&fitting);
    // [手順] - 収まらない実行で確かめる。
    cplat_internal_shutdown_relay_notice exceeding_result = cplat_internal_shutdown_relay_check(&exceeding);
    int late_result = cplat_internal_shutdown_relay_begin(&late, &doorbell); // [手順] - 保留の間に新しく登録する。
    test_shutdown_relay_signal_done(); // [手順] - 待つ実行が子の終了を見届けたことを知らせる。
    handler.join();

    // Assert
    // [確認_正常系] - 収まる実行は REQUEST (終了の依頼と猶予) を受けること。
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, fitting_result);
    // [確認_正常系] - 収まらない実行は FORCED (直ちに強制終了) を受けること。
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_FORCED, exceeding_result);
    // [確認_正常系] - 保留の間の新しい登録が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, late_result);

    // Cleanup
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 上限の取得に失敗した場合は、すべての実行のジョブを直ちに強制終了し、待たずに進むことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_limit_query_failure_forces_all_waiters)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = 0;
    HANDLE job = reinterpret_cast<HANDLE>(0x710);

    test_shutdown_relay_reset();
    waiter.grace_ms = 0U;
    waiter.job = job;
    // [状態] - 猶予時間 0 の実行を登録する。
    // [状態確認] - cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&waiter, &doorbell));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SPI_GETWAITTOKILLTIMEOUT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SystemParametersInfoW() から FALSE を返す。
    EXPECT_CALL(mock_windows, SystemParametersInfoW(_, _, _, SPI_GETWAITTOKILLTIMEOUT, 0U, _, 0U))
        .WillOnce(Return(FALSE));

    // [Pre-Assert確認_異常系] - ジョブを、終了コード CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE で 1 回強制終了すること。
    // [Pre-Assert手順] - TerminateJobObject() から TRUE を返す。
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, job, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
        .WillOnce(Return(TRUE));

    // Act
    test_shutdown_relay_hold(CTRL_LOGOFF_EVENT); // [手順] - CTRL_LOGOFF_EVENT の保留を行う (待たずに戻る)。
    cplat_internal_shutdown_relay_notice result =
        cplat_internal_shutdown_relay_check(&waiter); // [手順] - 登録した実行で確かめる。
    cplat_internal_shutdown_relay_end(&waiter);       // [手順] - 強制終了された実行の登録を解除する (戻ること)。

    // Assert
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_FORCED, result); // [確認_異常系] - 実行が FORCED を受けること。

    // Cleanup
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// CTRL_C_EVENT では上限を取得せず、猶予時間に関係なく実行の終了を待つことの確認
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_ctrl_c_waits_without_limit)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = 0;

    test_shutdown_relay_reset();
    waiter.grace_ms = 600000U;
    waiter.job = reinterpret_cast<HANDLE>(0x720);
    // [状態] - 長い猶予時間の実行を登録する。
    // [状態確認] - cplat_internal_shutdown_relay_begin() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_shutdown_relay_begin(&waiter, &doorbell));

    // Pre-Assert
    EXPECT_CALL(mock_windows, SystemParametersInfoW(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - SystemParametersInfoW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - TerminateJobObject() が呼び出されないこと。

    // Act
    std::thread handler([]() { test_shutdown_relay_hold(CTRL_C_EVENT); }); // [手順] - CTRL_C_EVENT の保留を始める。
    // [手順] - 登録した実行で確かめる。
    cplat_internal_shutdown_relay_notice result = wait_until_relay_notified(&waiter);
    test_shutdown_relay_signal_done(); // [手順] - 待つ実行が子の終了を見届けたことを知らせる。
    handler.join();

    // Assert
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, result); // [確認_正常系] - 実行が REQUEST を受けること。

    // Cleanup
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback がない親のコンソール制御ハンドラーが、中継の登録の開始の直後に親の終了を決めた場合、登録が CPLAT_ERR_CANCELED を返し、ハンドラーが待たずに進むことの確認 (AC-34)
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_begin_is_canceled_when_console_event_arrives_during_registration)
{
    // Arrange
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = 0;
    cplat_local_lock *relay_lock = static_cast<cplat_local_lock *>(test_shutdown_relay_lock());

    test_shutdown_relay_reset();
    // [状態] - 中継の一覧の排他ロックを作る。
    // [状態確認] - 中継の一覧の排他ロックが NULL でないこと。
    ASSERT_NE(nullptr, relay_lock);
    waiter.job = reinterpret_cast<HANDLE>(0x730);
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 中継の一覧以外の排他ロックは任意の回数取得されること。
    // [Pre-Assert確認_正常系] - 中継の一覧の排他ロックが、ハンドラーと登録で 2 回取得されること。
    // [Pre-Assert手順] - 登録が排他ロックを取得する直前に、別のスレッドで CTRL_C_EVENT の保留を終える。2 回目は実処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(relay_lock, _))
        .WillOnce(
            [](cplat_local_lock *lock, cplat_timespan timeout)
            {
                std::thread handler([]() { test_shutdown_relay_hold(CTRL_C_EVENT); });
                handler.join();
                return delegate_real_cplat_local_lock_lock(lock, timeout);
            })
        .WillOnce(delegate_real_cplat_local_lock_lock);
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - TerminateJobObject() が呼び出されないこと。

    // Act
    int result = cplat_internal_shutdown_relay_begin(&waiter, &doorbell); // [手順] - 中継の対象として登録を始める。
    int active = test_shutdown_relay_active_count();

    // Assert
    // [確認_正常系] - 親の終了が決まった直後に登録を始めた実行が CPLAT_ERR_CANCELED を返すこと。
    EXPECT_EQ(CPLAT_ERR_CANCELED, result);
    EXPECT_EQ(0, active); // [確認_正常系] - 取り消した登録が待機中に数えられていないこと。

    // Cleanup
    // 後始末も中継の一覧の排他ロックを使うため、その前に排他ロックの期待を検証して外す。
    Mock::VerifyAndClearExpectations(&mock_cplat);
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 終了要求 callback がない親のコンソール制御ハンドラーが、中継の登録の完了の直後に親の終了を決めた場合、登録した実行へ中継し、その終了を待つことの確認 (AC-34 の境界)
// [サブ手順参照 名前=shutdownTest.SetUp]
TEST_F(shutdownTest, test_relay_begin_is_relayed_when_console_event_arrives_after_registration)
{
    // Arrange
    cplat_internal_shutdown_relay_waiter waiter = {};
    intptr_t doorbell = 0;
    cplat_local_lock *relay_lock = static_cast<cplat_local_lock *>(test_shutdown_relay_lock());
    std::thread handler;

    test_shutdown_relay_reset();
    // [状態] - 中継の一覧の排他ロックを作る。
    // [状態確認] - 中継の一覧の排他ロックが NULL でないこと。
    ASSERT_NE(nullptr, relay_lock);
    waiter.job = reinterpret_cast<HANDLE>(0x731);
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_unlock(_))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 中継の一覧以外の排他ロックは任意の回数解放されること。
    // [Pre-Assert確認_正常系] - 中継の一覧の排他ロックが、登録、ハンドラー、確認で 3 回解放されること。
    // [Pre-Assert手順] - 登録が排他ロックを解放した直後に、別のスレッドで CTRL_C_EVENT の保留を始める。2 回目以降は実処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_local_lock_unlock(relay_lock))
        .Times(3)
        .WillOnce(
            [&handler](cplat_local_lock *lock)
            {
                delegate_real_cplat_local_lock_unlock(lock);
                handler = std::thread([]() { test_shutdown_relay_hold(CTRL_C_EVENT); });
            })
        .WillRepeatedly(delegate_real_cplat_local_lock_unlock);
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - TerminateJobObject() が呼び出されないこと。

    // Act
    int result = cplat_internal_shutdown_relay_begin(&waiter, &doorbell); // [手順] - 中継の対象として登録する。
    // [手順] - ハンドラーの中継の通知を待つ。
    DWORD wait_result = WaitForSingleObject(reinterpret_cast<HANDLE>(doorbell), 10000U);
    cplat_internal_shutdown_relay_notice check_result =
        cplat_internal_shutdown_relay_check(&waiter); // [手順] - 登録した実行で確かめる。
    test_shutdown_relay_signal_done();                // [手順] - 待つ実行が子の終了を見届けたことを知らせる。

    if (handler.joinable())
    {
        handler.join();
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, result);           // [確認_正常系] - 登録を終えた後の終了要求では、登録が成功していること。
    EXPECT_EQ(WAIT_OBJECT_0, wait_result); // [確認_正常系] - ハンドラーが登録した実行へ通知すること。
    EXPECT_EQ(CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST, check_result); // [確認_正常系] - 登録した実行へ中継が届くこと。

    // Cleanup
    // 後始末も中継の一覧の排他ロックを使うため、その前に排他ロックの期待を検証して外す。
    Mock::VerifyAndClearExpectations(&mock_cplat);
    test_shutdown_relay_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]
#endif

// ===== 内部の後始末の段のテスト =====

namespace
{

int g_internal_cleanup_call_count = 0;
int g_internal_cleanup_order[8] = {};

void reset_internal_cleanup_records()
{
    g_internal_cleanup_call_count = 0;
    memset(g_internal_cleanup_order, 0, sizeof(g_internal_cleanup_order));
}

void internal_cleanup_callback_1(void)
{
    g_internal_cleanup_order[g_internal_cleanup_call_count++] = 1;
}

void internal_cleanup_callback_2(void)
{
    g_internal_cleanup_order[g_internal_cleanup_call_count++] = 2;
}

void internal_cleanup_callback_3(void)
{
    g_internal_cleanup_order[g_internal_cleanup_call_count++] = 3;
}

} // namespace

// 内部の後始末の登録が成功することの確認
TEST_F(shutdownTest, internal_cleanup_register_succeeds)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();

    // Pre-Assert

    // Act
    int result = cplat_internal_cleanup_register(internal_cleanup_callback_1);

    // Assert
    EXPECT_EQ(CPLAT_OK, result);                          // [確認_正常系] - 登録が成功すること。
    EXPECT_EQ(1, test_shutdown_internal_cleanup_count()); // [確認_正常系] - 登録数が 1 であること。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 内部の後始末が登録の逆順で実行されることの確認
TEST_F(shutdownTest, internal_cleanup_executes_in_reverse_order)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();
    cplat_internal_cleanup_register(internal_cleanup_callback_1);
    cplat_internal_cleanup_register(internal_cleanup_callback_2);
    cplat_internal_cleanup_register(internal_cleanup_callback_3);

    // Pre-Assert
    EXPECT_EQ(3, test_shutdown_internal_cleanup_count()); // [Pre-Assert確認_正常系] - 登録数が 3 であること。

    // Act
    test_shutdown_invoke_internal_cleanup();

    // Assert
    EXPECT_EQ(3, g_internal_cleanup_call_count); // [確認_正常系] - 3 回呼ばれること。
    EXPECT_EQ(3, g_internal_cleanup_order[0]);   // [確認_正常系] - 1 回目は最後に登録したコールバック。
    EXPECT_EQ(2, g_internal_cleanup_order[1]);   // [確認_正常系] - 2 回目は 2 番目に登録したコールバック。
    EXPECT_EQ(1, g_internal_cleanup_order[2]);   // [確認_正常系] - 3 回目は最初に登録したコールバック。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// NULL を登録しようとすると CPLAT_ERR_INVALID_ARGUMENT になることの確認
TEST_F(shutdownTest, internal_cleanup_register_rejects_null)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();

    // Pre-Assert

    // Act
    int result = cplat_internal_cleanup_register(nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);        // [確認_異常系] - NULL は拒否されること。
    EXPECT_EQ(0, test_shutdown_internal_cleanup_count()); // [確認_異常系] - 登録数が 0 のままであること。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 内部の後始末を 2 回呼んでも安全なことの確認
TEST_F(shutdownTest, internal_cleanup_can_be_called_twice)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();
    cplat_internal_cleanup_register(internal_cleanup_callback_1);

    // Pre-Assert

    // Act
    test_shutdown_invoke_internal_cleanup();
    int first_count = g_internal_cleanup_call_count;
    test_shutdown_invoke_internal_cleanup();
    int second_count = g_internal_cleanup_call_count;

    // Assert
    EXPECT_EQ(1, first_count);  // [確認_正常系] - 1 回目は呼ばれること。
    EXPECT_EQ(2, second_count); // [確認_正常系] - 2 回目も呼ばれること (冪等性はコールバック側の責任)。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 登録なしで後始末を呼んでも安全なことの確認
TEST_F(shutdownTest, internal_cleanup_handles_empty_list)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();

    // Pre-Assert
    EXPECT_EQ(0, test_shutdown_internal_cleanup_count()); // [Pre-Assert確認_正常系] - 登録数が 0 であること。

    // Act
    test_shutdown_invoke_internal_cleanup();

    // Assert
    EXPECT_EQ(0, g_internal_cleanup_call_count); // [確認_正常系] - 何も呼ばれないこと。

    // Cleanup
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 登録簿上限を超えた登録が拒否されることの確認
TEST_F(shutdownTest, internal_cleanup_register_rejects_when_full)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    const int max_count = test_shutdown_internal_cleanup_max();
    int last_ok_result = CPLAT_OK;
    int overflow_result = CPLAT_OK;

    // Pre-Assert

    // Act
    for (int i = 0; i < max_count; i++)
    {
        last_ok_result = cplat_internal_cleanup_register(internal_cleanup_callback_1);
    }

    overflow_result = cplat_internal_cleanup_register(internal_cleanup_callback_2);

    // Assert
    EXPECT_EQ(CPLAT_OK, last_ok_result);                          // [確認_正常系] - 上限までは登録できること。
    EXPECT_EQ(max_count, test_shutdown_internal_cleanup_count()); // [確認_正常系] - 登録数が上限に達していること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, overflow_result);         // [確認_異常系] - 上限を超えた登録が拒否されること。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// シグナルの経路 (cplat_shutdown_invoke_for_test) では内部の後始末を実行しないことの確認
// (内部の後始末は shutdown_atexit_callback からのみ呼ばれるため)
TEST_F(shutdownTest, internal_cleanup_not_called_via_signal_path)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();
    cplat_internal_cleanup_register(internal_cleanup_callback_1);
    int id1 = 1;
    cplat_shutdown_register(record_callback, &id1);

    // Pre-Assert
    EXPECT_EQ(
        1, test_shutdown_internal_cleanup_count()); // [Pre-Assert確認_正常系] - 内部の後始末が 1 件登録されていること。

    // Act - シグナルの経路を模擬 (cplat_shutdown_invoke_for_test は invoke_shutdown_callbacks_once を呼ぶ)
#if defined(PLATFORM_LINUX)
    cplat_shutdown_event signal_event =
        make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER, SIGTERM);
#elif defined(PLATFORM_WINDOWS)
    cplat_shutdown_event signal_event = make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT,
                                                   CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE, CTRL_C_EVENT);
#endif
    int invoked = 0;
    cplat_shutdown_invoke_for_test(&signal_event, &invoked);

    // Assert
    EXPECT_EQ(1, invoked);                       // [確認_正常系] - 利用者の終了コールバックは実行されること。
    EXPECT_EQ(1, g_call_count);                  // [確認_正常系] - 利用者コールバックが 1 回呼ばれること。
    EXPECT_EQ(0, g_internal_cleanup_call_count); // [確認_正常系] - 内部の後始末は呼ばれないこと。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
    cplat_shutdown_reset_for_test();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// シグナルの経路で利用者の終了処理を実行した後でも、atexit の処理では内部の後始末を実行することの確認
TEST_F(shutdownTest, internal_cleanup_called_in_atexit_even_after_signal_path)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();
    cplat_internal_cleanup_register(internal_cleanup_callback_1);
    int id1 = 1;
    cplat_shutdown_register(record_callback, &id1);

    // Pre-Assert

    // Act - シグナルの経路を先に実行
#if defined(PLATFORM_LINUX)
    cplat_shutdown_event signal_event =
        make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT, CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER, SIGTERM);
#elif defined(PLATFORM_WINDOWS)
    cplat_shutdown_event signal_event = make_event(CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT,
                                                   CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE, CTRL_C_EVENT);
#endif
    cplat_shutdown_invoke_for_test(&signal_event, nullptr);

    int call_count_after_signal = g_internal_cleanup_call_count;

    // Act - atexit の経路を後で実行 (内部の後始末を直接呼ぶことで模擬)
    test_shutdown_invoke_internal_cleanup();

    // Assert
    EXPECT_EQ(0, call_count_after_signal);       // [確認_正常系] - シグナル経路では内部の後始末は呼ばれないこと。
    EXPECT_EQ(1, g_internal_cleanup_call_count); // [確認_正常系] - atexit() 経路では内部の後始末が呼ばれること。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
    cplat_shutdown_reset_for_test();
}
// [サブ手順参照 名前=shutdownTest.TearDown]

// 利用者の終了処理の後に内部の後始末が動くことの順序確認
// (これは実際の shutdown_atexit_callback の動作をテストするもの。実際にはテスト内で再現困難なため、
// invoke_shutdown_callbacks_once と invoke_internal_cleanup を別々に呼んで順序を確認する)
TEST_F(shutdownTest, internal_cleanup_runs_after_user_callbacks)
{
    // Arrange
    test_shutdown_internal_cleanup_reset();
    reset_internal_cleanup_records();

    // 順序を記録するために、利用者コールバックでも g_internal_cleanup_order を使う
    static int s_user_callback_recorded = 0;
    s_user_callback_recorded = 0;

    struct
    {
        static void user_callback(const cplat_shutdown_event *, void *)
        {
            // 利用者コールバックでは 100 を記録
            g_internal_cleanup_order[g_internal_cleanup_call_count++] = 100;
            s_user_callback_recorded = 1;
        }
    } helper;

    cplat_shutdown_register(helper.user_callback, nullptr);
    cplat_internal_cleanup_register(internal_cleanup_callback_1); // 1 を記録

    // Pre-Assert

    // Act - 利用者コールバックを実行
    cplat_shutdown_event event = make_event(CPLAT_SHUTDOWN_REASON_NORMAL_EXIT, CPLAT_SHUTDOWN_CODE_KIND_NONE, 0);
    cplat_shutdown_invoke_for_test(&event, nullptr);

    int count_after_user = g_internal_cleanup_call_count;

    // Act - 内部の後始末を実行
    test_shutdown_invoke_internal_cleanup();

    // Assert
    EXPECT_EQ(1, s_user_callback_recorded);      // [確認_正常系] - 利用者コールバックが実行されたこと。
    EXPECT_EQ(1, count_after_user);              // [確認_正常系] - 利用者コールバック後は 1 回 (利用者コールバック分)。
    EXPECT_EQ(2, g_internal_cleanup_call_count); // [確認_正常系] - 内部の後始末後は 2 回。
    EXPECT_EQ(100, g_internal_cleanup_order[0]); // [確認_正常系] - 1 回目は利用者コールバック (100)。
    EXPECT_EQ(1, g_internal_cleanup_order[1]);   // [確認_正常系] - 2 回目は内部の後始末コールバック (1)。

    // Cleanup
    test_shutdown_internal_cleanup_reset();
    cplat_shutdown_reset_for_test();
}
// [サブ手順参照 名前=shutdownTest.TearDown]
