#include <testfw.h>
#include "../../../cplat_test_timespan.h"

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/sync/sync.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>

namespace
{

// スレッド関数に arg を渡す。終了の印を立てる
void holding_module_set_flag(void *arg)
{
    *static_cast<volatile LONG *>(arg) = 1;
}

} // namespace

class syncHoldingModuleWindowsTest : public Test
{
};

// 参照を保持したスレッドが関数を実行し、join で終わることの確認
// (FreeLibraryAndExitThread で終わったスレッドを join できることの確認)
TEST_F(syncHoldingModuleWindowsTest, runs_and_joins)
{
    // Arrange
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    volatile LONG flag = 0;         // [状態] - スレッド関数が立てる印を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, holding_module_set_flag,
        const_cast<LONG *>(&flag)); // [手順] - cplat_thread_create_holding_module() を呼び出す。
    int actual_ret_join =
        cplat_thread_join(thread, cplat_test_timespan_infinity()); // [手順] - cplat_thread_join() で終了を待つ。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_join); // [確認_正常系] - cplat_thread_join() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, flag);                   // [確認_正常系] - スレッド関数が arg に印を立てていること。
}

// 参照を保持したスレッドを detach しても、スレッド関数が実行されることの確認
TEST_F(syncHoldingModuleWindowsTest, can_detach)
{
    // Arrange
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    volatile LONG flag = 0;         // [状態] - スレッド関数が立てる印を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, holding_module_set_flag,
        const_cast<LONG *>(&flag)); // [手順] - cplat_thread_create_holding_module() を呼び出す。
    cplat_thread_detach(thread);    // [手順] - cplat_thread_detach() で切り離す。
    for (int i = 0; i < 500 && flag == 0; i++)
    {
        Sleep(10); // [手順] - 印が立つまで (最大 500 回) 10 ミリ秒ずつ待つ。
    }

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, flag);    // [確認_正常系] - 切り離した後もスレッド関数が arg に印を立てること。
}

// NULL の引数を拒否することの確認
TEST_F(syncHoldingModuleWindowsTest, rejects_null_arguments)
{
    // Arrange
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret_thread = cplat_thread_create_holding_module(
        nullptr, holding_module_set_flag, nullptr); // [手順] - thread に nullptr を指定して呼び出す。
    int actual_ret_func =
        cplat_thread_create_holding_module(&thread, nullptr, nullptr); // [手順] - func に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - thread が nullptr の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_thread);
    // [確認_異常系] - func が nullptr の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_func);
}

#endif /* PLATFORM_WINDOWS */
