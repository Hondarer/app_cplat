#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>
    #include <TraceLoggingProvider.h>
    #include <testfw.h>
    #include <cplat/trace/etw.h>

    #include <mutex>
    #include <vector>
    #include <string>
    #include <utility>
    #include <cstdio>

    #include "etwSessionIntegrationTestSupport.h"

class etwSessionIntegrationTest : public Test
{
};

// NULL セッションで stop を呼び出しても安全なことの確認
TEST_F(etwSessionIntegrationTest, test_session_stop_with_null)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_etw_session_stop(nullptr); // [手順] - nullptr のセッションを指定して cplat_etw_session_stop() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(nullptr を渡した cplat_etw_session_stop() がクラッシュしないことの確認)
}

// session_start の必須引数 NULL が ERR_INVALID_ARGUMENT で拒否されることの確認
TEST_F(etwSessionIntegrationTest, test_session_start_null_params)
{
    // Arrange
    cplat_etw_session *session = nullptr; // [状態] - session の受け取り先を nullptr で初期化する。

    // Pre-Assert

    // Act
    int actual_ret_null_name = cplat_etw_session_start(
        nullptr, TEST_PROVIDER_GUID, collect_callback, nullptr,
        &session); // [手順] - session_name に nullptr を指定して cplat_etw_session_start() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_name); // [確認_異常系] - session_name が nullptr の cplat_etw_session_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        nullptr,
        session); // [確認_異常系] - session_name が nullptr の cplat_etw_session_start() の後の session が nullptr であること。

    // Act_2
    int actual_ret_null_provider_guid = cplat_etw_session_start(
        "test", nullptr, collect_callback, nullptr,
        &session); // [手順] - provider_guid に nullptr を指定して cplat_etw_session_start() を呼び出す。

    // Assert_2
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_provider_guid); // [確認_異常系] - provider_guid が nullptr の cplat_etw_session_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。

    // Act_3
    int actual_ret_null_callback = cplat_etw_session_start(
        "test", TEST_PROVIDER_GUID, nullptr, nullptr,
        &session); // [手順] - callback に nullptr を指定して cplat_etw_session_start() を呼び出す。

    // Assert_3
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_callback); // [確認_異常系] - callback が nullptr の cplat_etw_session_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。

    // Act_4
    int actual_ret_null_session_out = cplat_etw_session_start(
        "test", TEST_PROVIDER_GUID, collect_callback, nullptr,
        nullptr); // [手順] - session の受け取り先に nullptr を指定して cplat_etw_session_start() を呼び出す。

    // Assert_4
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_session_out); // [確認_異常系] - 受け取り先が nullptr の cplat_etw_session_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 不正な GUID 文字列が ERR_INVALID_ARGUMENT で拒否されることの確認
TEST_F(etwSessionIntegrationTest, test_session_start_invalid_guid)
{
    // Arrange
    cplat_etw_session *session = nullptr; // [状態] - session の受け取り先を nullptr で初期化する。

    // Pre-Assert

    // Act
    int actual_ret_invalid_guid = cplat_etw_session_start(
        "test", "not-a-guid", collect_callback, nullptr,
        &session); // [手順] - 不正な GUID 文字列 "not-a-guid" を指定して cplat_etw_session_start() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_invalid_guid); // [確認_異常系] - cplat_etw_session_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        nullptr,
        session); // [確認_異常系] - 不正な GUID 文字列 "not-a-guid" の cplat_etw_session_start() の後の session が nullptr であること。
}

#endif /* PLATFORM_ */
