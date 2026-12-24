#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    // testfw.h が using namespace std; を行う前に Windows SDK を取り込み、byte のあいまいさを避ける。
    #include <cplat/base/windows_sdk.h>

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstring>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/base/result.h>
    #include <cplat/trace/eventlog.h>
    #include <cplat/trace/tracer.h>

    #include "trace_eventlog.inject.h"

using testing::_;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;

namespace
{

/** RegisterEventSourceW() の mock が返すハンドル (偽の値)。 */
HANDLE const kSource = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x4001U));

/** S-1-5-21-1-2-3-101 の SID。 */
const BYTE kUserSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                         0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 101U, 0U, 0U, 0U};

/** S-1-5-21-1-2-3-101 の USER の識別子を作る。 */
cplat_account_id make_user_id()
{
    cplat_account_id id = {};

    id.kind = CPLAT_ACCOUNT_KIND_USER;
    id.size = static_cast<uint32_t>(sizeof(kUserSid));
    std::memcpy(id.value, kUserSid, sizeof(kUserSid));

    return id;
}

} // namespace

class traceEventlogTest : public Test
{
  protected:
    // [サブ手順 名前=traceEventlogTest.SetUp]
    void SetUp() override
    {
        test_trace_eventlog_reset_user_sid_cache(); // [状態] - ユーザーの SID を取得していない状態にする。
    }
    // [サブ手順終了]
};

// 実行ユーザーの SID を最初の書き込みで 1 回だけ取得し、以後の書き込みでも使うことの確認
// [サブ手順参照 名前=traceEventlogTest.SetUp]
TEST_F(traceEventlogTest, write_passes_user_sid_obtained_once)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    std::vector<bool> sid_matches;
    // [状態] - RegisterEventSourceW() から偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_windows, RegisterEventSourceW(_, _, _, _, _)).WillByDefault(Return(kSource));
    // [状態] - DeregisterEventSource() から TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, DeregisterEventSource(_, _, _, _)).WillByDefault(Return(TRUE));
    // [状態] - "traceEventlogTest" を指定してシンクを作る。
    cplat_eventlog_sink *sink = cplat_eventlog_sink_create("traceEventlogTest");
    ASSERT_NE(nullptr, sink); // [状態確認] - シンクを作れること。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_internal_account_id_from_process() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_account_id_from_process() から、S-1-5-21-1-2-3-101 の識別子を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_account_id_from_process(_, _))
        .WillOnce(DoAll(SetArgPointee<0>(make_user_id()), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - ReportEventW() が 2 回呼び出されること。
    // [Pre-Assert手順] - ReportEventW() から、受け取った SID が S-1-5-21-1-2-3-101 と等しいかを記録して TRUE を返す。
    EXPECT_CALL(mock_windows, ReportEventW(_, _, _, kSource, _, _, _, _, _, _, _, _))
        .Times(2)
        .WillRepeatedly(
            [&sid_matches](const char *, const int, const char *, HANDLE, WORD, WORD, DWORD, PSID user_sid, WORD, DWORD,
                           LPCWSTR *, LPVOID) -> BOOL
            {
                sid_matches.push_back(user_sid != nullptr && EqualSid(user_sid, const_cast<BYTE *>(kUserSid)) != FALSE);
                return TRUE;
            });

    // Act
    const int first_ret = cplat_eventlog_sink_write(sink, CPLAT_TRACE_LEVEL_INFO, 0, nullptr, 0,
                                                    "first"); // [手順] - 1 件目を書き込む。
    const int second_ret = cplat_eventlog_sink_write(sink, CPLAT_TRACE_LEVEL_INFO, 0, nullptr, 0,
                                                     "second"); // [手順] - 2 件目を書き込む。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_ret);  // [確認_正常系] - 1 件目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_ret); // [確認_正常系] - 2 件目の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 2 件とも、取得したユーザーの SID を渡すこと。
    EXPECT_EQ((std::vector<bool>{true, true}), sid_matches);

    // Cleanup
    cplat_eventlog_sink_dispose(sink);
}

// 実行ユーザーの SID を取得できない場合に、不正な SID を渡さず、ユーザーなし (NULL) で書き込むことの確認
// [サブ手順参照 名前=traceEventlogTest.SetUp]
TEST_F(traceEventlogTest, write_passes_null_sid_when_user_is_unavailable)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    // [状態] - RegisterEventSourceW() から偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_windows, RegisterEventSourceW(_, _, _, _, _)).WillByDefault(Return(kSource));
    // [状態] - DeregisterEventSource() から TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, DeregisterEventSource(_, _, _, _)).WillByDefault(Return(TRUE));
    // [状態] - "traceEventlogTest" を指定してシンクを作る。
    cplat_eventlog_sink *sink = cplat_eventlog_sink_create("traceEventlogTest");
    ASSERT_NE(nullptr, sink); // [状態確認] - シンクを作れること。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_account_id_from_process() が 1 回呼び出されること。(失敗の後に再試行しないことの確認)
    // [Pre-Assert手順] - cplat_internal_account_id_from_process() から、識別子を設定せずに CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_account_id_from_process(_, _)).WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    // [Pre-Assert確認_異常系] - ReportEventW() が、ユーザーの SID に NULL を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - ReportEventW() から TRUE を返す。
    EXPECT_CALL(mock_windows, ReportEventW(_, _, _, kSource, _, _, _, nullptr, _, _, _, _))
        .Times(2)
        .WillRepeatedly(Return(TRUE));

    // Act
    const int first_ret = cplat_eventlog_sink_write(sink, CPLAT_TRACE_LEVEL_INFO, 0, nullptr, 0,
                                                    "first"); // [手順] - 1 件目を書き込む。
    const int second_ret = cplat_eventlog_sink_write(sink, CPLAT_TRACE_LEVEL_INFO, 0, nullptr, 0,
                                                     "second"); // [手順] - 2 件目を書き込む。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_ret);  // [確認_異常系] - 1 件目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_ret); // [確認_異常系] - 2 件目の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_eventlog_sink_dispose(sink);
}

#endif /* PLATFORM_WINDOWS */
